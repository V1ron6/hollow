// Hollow - hand-gesture control for Windows.
// webcam -> hand landmarks -> cursor / click / drag / scroll / swipe shortcuts.
#include <opencv2/core/utility.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <memory>
#include <string>
#include <vector>

#include "capture/camera.h"
#include "gesture/calibration.h"
#include "gesture/cursor_mapper.h"
#include "gesture/engine.h"
#include "gesture/point_guard.h"
#include "gesture/hand_features.h"
#include "gesture/pinch.h"
#include "input/keyboard.h"
#include "input/launch.h"
#include "input/mouse.h"
#include "input/system.h"
#include "settings/settings.h"
#include "ui/settings_window.h"
#include "ui/tray.h"
#include "vision/hand_tracker.h"

namespace fs = std::filesystem;
namespace g = hollow::gesture;
using Clock = std::chrono::steady_clock;

static fs::path exeDirOf(const char* argv0) { return fs::absolute(fs::path(argv0)).parent_path(); }

// Looks next to the exe, in the working dir, then two levels up (running from build/Release).
static fs::path findFile(const fs::path& exeDir, const fs::path& rel) {
    for (const fs::path& base : {exeDir, fs::path("."), exeDir / ".." / ".."})
        if (fs::exists(base / rel)) return base / rel;
    return {};
}

// MediaPipe hand skeleton.
static const int kBones[][2] = {{0, 1},  {1, 2},   {2, 3},   {3, 4},   {0, 5},   {5, 6},   {6, 7},
                                {7, 8},  {5, 9},   {9, 10},  {10, 11}, {11, 12}, {9, 13},  {13, 14},
                                {14, 15}, {15, 16}, {13, 17}, {17, 18}, {18, 19}, {19, 20}, {0, 17}};

static void apply(const std::vector<g::ClickEvent>& events) {
    for (const auto& e : events) {
        const auto b = e.button == g::Button::Left ? hollow::input::Button::Left : hollow::input::Button::Right;
        if (e.down) hollow::input::buttonDown(b);
        else hollow::input::buttonUp(b);
    }
}

// Load config; on any problem keep `current` and say why. Returns true if `current` was replaced.
static bool loadSettings(const fs::path& path, hollow::settings::Settings& current) {
    if (path.empty()) { std::printf("config: gestures.json not found, using built-in defaults\n"); return false; }
    hollow::settings::Settings s;
    std::string err;
    if (!hollow::settings::loadFile(path.string(), s, err)) {
        std::printf("config: %s\n        keeping previous settings\n", err.c_str());
        return false;
    }
    for (const auto& w : s.warnings) std::printf("config: %s\n", w.c_str());
    std::printf("config: loaded %s (%zu swipe bindings, %zu launch apps)\n", path.string().c_str(), s.bindings.size(), s.launch.apps.size());
    current = std::move(s);
    return true;
}

// Per-user calibration lives in %APPDATA%\Hollow so it survives reinstalls and needs no admin rights.
static fs::path calibrationPath(const fs::path& exeDir) {
    if (const char* appdata = std::getenv("APPDATA")) return fs::path(appdata) / "Hollow" / "calibration.json";
    return exeDir / "config" / "calibration.json";
}

// The settings window saves here; it wins over the config that ships next to the exe.
static fs::path userConfigPath(const fs::path& exeDir) {
    if (const char* appdata = std::getenv("APPDATA")) return fs::path(appdata) / "Hollow" / "gestures.json";
    return exeDir / "config" / "gestures.user.json";
}

static void applyCalibration(const fs::path& path, hollow::settings::Settings& s) {
    std::string err;
    if (hollow::settings::loadCalibration(path.string(), s, err))
        std::printf("calibration: loaded %s\n", path.string().c_str());
    else if (!err.empty())
        std::printf("calibration: %s (ignored)\n", err.c_str());
}

int main(int argc, char** argv) {
    bool startHidden = false, useTray = true;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--minimized") startHidden = true;
        else if (a == "--no-tray") useTray = false;
        else if (a == "--help" || a == "-h") {
            std::printf("hollow [--minimized] [--no-tray]\n  --minimized  start with the camera preview and console hidden (tray only)\n"
                        "  --no-tray    no notification-area icon\n");
            return 0;
        }
    }
    hollow::input::enableDpiAwareness();

    const fs::path exeDir = exeDirOf(argv[0]);
    const fs::path models = findFile(exeDir, "models/palm_detection_mediapipe_2023feb.onnx").parent_path();
    if (models.empty()) { std::fprintf(stderr, "models/ folder not found next to the exe\n"); return 1; }

    hollow::capture::Camera cam;
    if (!cam.ok()) { std::fprintf(stderr, "Camera not available\n"); return 1; }

    hollow::vision::HandTracker tracker((models / "palm_detection_mediapipe_2023feb.onnx").string(),
                                        (models / "handpose_estimation_mediapipe_2023feb.onnx").string());

    const fs::path shippedConfig = findFile(exeDir, "config/gestures.json");
    const fs::path userConfig = userConfigPath(exeDir);
    auto configPath = [&] { return fs::exists(userConfig) ? userConfig : shippedConfig; };
    const fs::path calibPath = calibrationPath(exeDir);
    hollow::settings::Settings settings = hollow::settings::defaults();
    loadSettings(configPath(), settings);
    applyCalibration(calibPath, settings);

    g::CursorMapper cursor(settings.cursor);
    g::ClickController clicks(settings.click);
    g::GestureEngine engine(settings);
    auto makeGuard = [&] {
        g::PointGuard::Config c;
        c.enabled = settings.cursor.jumpGuard;
        c.maxSpeed = settings.cursor.maxSpeed;
        return g::PointGuard(c);
    };
    g::PointGuard guard = makeGuard();
    const auto& cc = cursor.config();

    // Which screen the hand covers (re-read on reload so an unplugged monitor falls back to the primary).
    const auto screen = hollow::input::screenSize();
    auto pickTarget = [&] {
        return hollow::pickMonitor(settings.cursor.monitor, hollow::input::monitors(), {0, 0, screen.w, screen.h});
    };
    hollow::Rect target = pickTarget();

    hollow::ui::SettingsWindow gui;
    std::unique_ptr<hollow::ui::Tray> tray;
    if (useTray) tray = std::make_unique<hollow::ui::Tray>();

    std::printf("Hollow\n"
                "  F8 toggle control (starts PAUSED)   F10 settings window   F6 calibrate   F7 reload   F9 / Esc quit\n"
                "  Pinch thumb+index = left click/drag   thumb+middle = right click\n"
                "  Fist = clutch (cursor frozen)   Two fingers up + move hand up/down = scroll\n"
                "  Three fingers or horns + fast swipe = shortcuts (see config/gestures.json)\n"
                "  Hold pinky / middle+ring+pinky / ring+pinky still = open an app\n"
                "  Tray icon: right-click for the menu, double-click for the settings window\n");

    bool enabled = false, f8Held = false, f7Held = false, f6Held = false, f10Held = false;
    bool wasModal = false, iconSet = false, showPreview = !startHidden;
    double lostFor = 0, flashFor = 0;
    std::string flash;
    std::optional<g::Calibrator> calib;
    cv::Mat frame;
    auto last = Clock::now();
    bool quit = false;

    auto syncTray = [&] { if (tray) tray->setState(enabled, showPreview); };
    auto say = [&](const std::string& msg, double sec) {
        flash = msg;
        flashFor = sec;
        if (!showPreview && tray) tray->notify("Hollow", msg);
    };
    auto setPreview = [&](bool on) {
        if (on == showPreview) return;
        showPreview = on;
        if (!on) cv::destroyWindow("hollow");
        iconSet = false;
        syncTray();
    };
    auto toggleControl = [&] {
        enabled = !enabled;
        apply(clicks.releaseAll());  // never leave a button held across a toggle
        cursor.reset();
        guard.reset();
        engine.reset();
        tracker.reset();
        syncTray();
        if (!showPreview) say(enabled ? "control ON" : "control paused", 1.0);
    };
    auto reload = [&] {
        apply(clicks.releaseAll());
        if (loadSettings(configPath(), settings)) {
            applyCalibration(calibPath, settings);
            cursor = g::CursorMapper(settings.cursor);
            clicks = g::ClickController(settings.click);
            engine = g::GestureEngine(settings);
            guard = makeGuard();
            target = pickTarget();
            say("config reloaded", 2.0);
        } else {
            say("config NOT reloaded (see console)", 2.0);
        }
    };
    auto toggleCalibration = [&] {
        apply(clicks.releaseAll());
        if (calib) { calib.reset(); say("calibration cancelled", 2.0); return; }
        calib.emplace();
        setPreview(true);  // you need to see the markers
        say("calibration: hold your hand still at the TOP-LEFT of your comfortable area", 4.0);
    };
    auto openSettings = [&] {
        apply(clicks.releaseAll());
        gui.open(settings, int(hollow::input::monitors().size()));
    };
    auto applySaved = [&](const hollow::settings::Settings& s) {
        std::string err;
        if (!hollow::settings::saveFile(userConfig.string(), s, err)) { say("settings NOT saved: " + err, 4.0); return; }
        apply(clicks.releaseAll());
        settings = s;
        cursor = g::CursorMapper(settings.cursor);
        clicks = g::ClickController(settings.click);
        engine = g::GestureEngine(settings);
        guard = makeGuard();
        target = pickTarget();
        say("settings saved", 2.0);
    };
    auto handle = [&](hollow::ui::Command c) {
        using C = hollow::ui::Command;
        switch (c) {
            case C::Toggle: toggleControl(); break;
            case C::Reload: reload(); break;
            case C::Calibrate: toggleCalibration(); break;
            case C::Settings: openSettings(); break;
            case C::TogglePreview: setPreview(!showPreview); break;
            case C::Quit: quit = true; break;
        }
    };

    syncTray();
    if (startHidden) hollow::input::hideConsole();

    while (!quit && cam.read(frame)) {
        const auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        dt = std::min(std::max(dt, 1e-3), 0.1);
        flashFor = std::max(0.0, flashFor - dt);

        cv::flip(frame, frame, 1);  // mirror: moving your hand right moves the cursor right
        const double aspect = double(frame.cols) / frame.rows;

        // Tray menu and global hotkeys.
        if (tray) for (const auto c : tray->poll()) handle(c);
        gui.pump();
        if (auto saved = gui.takeSaved()) applySaved(*saved);
        if (gui.takeCalibrateRequest() && !calib) toggleCalibration();
        const bool f8 = hollow::input::isKeyDown(hollow::input::kKeyF8);
        if (f8 && !f8Held) toggleControl();
        f8Held = f8;
        const bool f7 = hollow::input::isKeyDown(hollow::input::kKeyF7);
        if (f7 && !f7Held) reload();
        f7Held = f7;
        const bool f6 = hollow::input::isKeyDown(hollow::input::kKeyF6);
        if (f6 && !f6Held) toggleCalibration();
        f6Held = f6;
        const bool f10 = hollow::input::isKeyDown(hollow::input::kKeyF10);
        if (f10 && !f10Held) openSettings();
        f10Held = f10;
        if (hollow::input::isKeyDown(hollow::input::kKeyF9) || quit) break;

        const auto hand = tracker.track(frame);

        double rIndex = 1e9, rMiddle = 1e9;
        if (hand) {
            lostFor = 0;
            rIndex = g::pinchRatio(*hand, hollow::lm::IndexTip, aspect);
            rMiddle = g::pinchRatio(*hand, hollow::lm::MiddleTip, aspect);
        } else {
            lostFor += dt;
            if (lostFor > 0.3) cursor.reset();  // re-acquire without a smoothing jump
        }

        if (calib) {
            // Calibrating: the hand only draws the area, it does not control anything.
            const auto* p = hand ? &(*hand)[cc.landmark] : nullptr;
            calib->update(p != nullptr, p ? p->x : 0.f, p ? p->y : 0.f, dt);
            if (calib->state() == g::Calibrator::State::Done) {
                const auto& r = calib->region();
                std::string err;
                if (hollow::settings::saveCalibration(calibPath.string(), r.x0, r.y0, r.x1, r.y1, err)) {
                    settings.cursor.x0 = r.x0; settings.cursor.y0 = r.y0;
                    settings.cursor.x1 = r.x1; settings.cursor.y1 = r.y1;
                    cursor = g::CursorMapper(settings.cursor);
                    guard.reset();
                    say("calibration saved", 3.0);
                } else {
                    say("calibration NOT saved: " + err, 4.0);
                }
                calib.reset();
                engine.reset();
            } else if (calib->state() == g::Calibrator::State::Failed) {
                say("calibration failed: " + calib->error(), 5.0);
                calib.reset();
            }
        }

        // Cursor point protection: a wrong detection must not teleport the cursor.
        const auto* gp = hand ? &(*hand)[cc.landmark] : nullptr;
        const auto gr = guard.update(gp != nullptr, gp ? gp->x : 0.f, gp ? gp->y : 0.f, dt, aspect);
        if (gr.relocked) cursor.reset();  // accepted jump: no smoothing glide across the screen

        const auto out = calib ? g::EngineOutput{} : engine.update(hand ? &*hand : nullptr, aspect, dt);
        if (wasModal && !out.modal) cursor.reset();  // no glide when the "mouse" is set back down
        wasModal = out.modal;

        if (enabled && !calib) {
            apply(clicks.update(gr.valid, rIndex, rMiddle, out.modal, dt));  // an unconfirmed hand cannot click
            if (gr.valid && !out.modal) {
                const auto [x, y] = cursor.map(gr.x, gr.y, dt, target.w, target.h);
                hollow::input::moveAbs(target.x + x, target.y + y);
            }
            if (out.scroll != 0) hollow::input::scroll(out.scroll);
            for (const auto& b : out.triggered) {
                if (!b.run.empty()) {
                    if (!hollow::input::launch(b.run, b.args)) say("could not open " + b.run, 2.0);
                } else {
                    for (int i = 0; i < b.repeat; ++i) hollow::input::sendChord(b.keys);
                }
                say(std::string("swipe ") + hollow::settings::directionName(b.dir) + " -> " + b.label, 1.5);
            }
            if (out.launch) {
                const bool ok = hollow::input::launch(out.launch->run, out.launch->args);
                say((ok ? "opened " : "could not open ") + out.launch->label, 2.0);
            }
        }

        if (!showPreview) continue;  // hidden: no drawing, the tray menu is the UI

        // Overlay.
        if (hand) {
            const auto& h = *hand;
            const cv::Size sz = frame.size();
            auto px = [&](int i) { return cv::Point(int(h[i].x * sz.width), int(h[i].y * sz.height)); };
            for (const auto& b : kBones) cv::line(frame, px(b[0]), px(b[1]), {255, 211, 34}, 2);
            for (int i = 0; i < 21; ++i) cv::circle(frame, px(i), 3, {255, 255, 255}, cv::FILLED);
            cv::circle(frame, px(cc.landmark), 8, {0, 200, 255}, 2);
            const bool pressed = clicks.leftDown() || clicks.rightDown();
            cv::line(frame, px(hollow::lm::ThumbTip), px(clicks.rightDown() ? hollow::lm::MiddleTip : hollow::lm::IndexTip),
                     pressed ? cv::Scalar(80, 255, 80) : cv::Scalar(120, 120, 120), pressed ? 4 : 1);
        }
        cv::rectangle(frame, {int(cc.x0 * frame.cols), int(cc.y0 * frame.rows)},
                      {int(cc.x1 * frame.cols), int(cc.y1 * frame.rows)}, {90, 90, 90}, 1);
        const double total = tracker.lastPalmMs() + tracker.lastLandmarkMs();
        cv::putText(frame, cv::format("%s | %.1f ms %s", enabled ? "CONTROL ON" : "PAUSED (F8)", total, tracker.tracking() ? "track" : "detect"), {10, 24},
                    cv::FONT_HERSHEY_SIMPLEX, 0.55, enabled ? cv::Scalar(80, 255, 80) : cv::Scalar(80, 80, 255), 2);
        cv::putText(frame,
                    cv::format("pinch idx %.2f mid %.2f  pose:%s %s%s", rIndex > 100 ? 0.0 : rIndex, rMiddle > 100 ? 0.0 : rMiddle,
                               g::poseName(out.pose), clicks.leftDown() ? "[LEFT] " : "", clicks.rightDown() ? "[RIGHT]" : ""),
                    {10, 48}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {230, 230, 230}, 1);
        if (calib) {
            const bool first = calib->state() == g::Calibrator::State::TopLeft;
            if (!first) {
                const cv::Point a(int(calib->firstX() * frame.cols), int(calib->firstY() * frame.rows));
                cv::drawMarker(frame, a, {80, 255, 80}, cv::MARKER_CROSS, 24, 2);
            }
            cv::putText(frame, first ? "CALIBRATE 1/2: hold your index knuckle at the TOP-LEFT of your comfortable area"
                                     : "CALIBRATE 2/2: now hold it at the BOTTOM-RIGHT",
                        {10, 72}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {0, 220, 255}, 1);
            const int w = frame.cols - 20, y = frame.rows - 44;
            cv::rectangle(frame, {10, y}, {10 + w, y + 10}, {90, 90, 90}, 1);
            cv::rectangle(frame, {10, y}, {10 + int(w * calib->progress()), y + 10}, {34, 211, 238}, cv::FILLED);
            cv::putText(frame, "F6 cancels", {10, y - 8}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {200, 200, 200}, 1);
        } else if (out.launchProgress > 0) {
            const int w = frame.cols - 20, y = frame.rows - 44;
            cv::rectangle(frame, {10, y}, {10 + w, y + 10}, {90, 90, 90}, 1);
            cv::rectangle(frame, {10, y}, {10 + int(w * out.launchProgress), y + 10},
                          enabled ? cv::Scalar(34, 211, 238) : cv::Scalar(120, 120, 120), cv::FILLED);
            cv::putText(frame, (enabled ? "hold to open: " : "(paused) ") + out.launchLabel, {10, y - 8},
                        cv::FONT_HERSHEY_SIMPLEX, 0.5, {34, 211, 238}, 1);
        }
        if (flashFor > 0)
            cv::putText(frame, flash, {10, frame.rows - 14}, cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 220, 255}, 2);

        cv::imshow("hollow", frame);
        if (cv::waitKey(1) == 27) break;  // Esc
        if (!iconSet) iconSet = hollow::input::setWindowIcon("hollow");
    }

    apply(clicks.releaseAll());  // quit/camera loss must not leave a button held
    return 0;
}
