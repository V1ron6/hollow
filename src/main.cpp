// Hollow - hand-gesture control for Windows (stages 0-3).
// webcam -> hand landmarks -> cursor / click / drag / scroll / swipe shortcuts.
#include <opencv2/core/utility.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "capture/camera.h"
#include "gesture/cursor_mapper.h"
#include "gesture/engine.h"
#include "gesture/hand_features.h"
#include "gesture/pinch.h"
#include "input/keyboard.h"
#include "input/mouse.h"
#include "input/system.h"
#include "settings/settings.h"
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
    std::printf("config: loaded %s (%zu swipe bindings)\n", path.string().c_str(), s.bindings.size());
    current = std::move(s);
    return true;
}

int main(int, char** argv) {
    const fs::path exeDir = exeDirOf(argv[0]);
    const fs::path models = findFile(exeDir, "models/palm_detection_mediapipe_2023feb.onnx").parent_path();
    if (models.empty()) { std::fprintf(stderr, "models/ folder not found next to the exe\n"); return 1; }

    hollow::capture::Camera cam;
    if (!cam.ok()) { std::fprintf(stderr, "Camera not available\n"); return 1; }

    hollow::vision::HandTracker tracker((models / "palm_detection_mediapipe_2023feb.onnx").string(),
                                        (models / "handpose_estimation_mediapipe_2023feb.onnx").string());

    const fs::path configPath = findFile(exeDir, "config/gestures.json");
    hollow::settings::Settings settings = hollow::settings::defaults();
    loadSettings(configPath, settings);

    g::CursorMapper cursor(settings.cursor);
    g::ClickController clicks(settings.click);
    g::GestureEngine engine(settings);
    const auto& cc = cursor.config();
    const auto screen = hollow::input::screenSize();

    std::printf("Hollow\n"
                "  F8 toggle control (starts PAUSED)   F7 reload config   F9 / Esc quit\n"
                "  Pinch thumb+index = left click/drag   thumb+middle = right click\n"
                "  Fist = clutch (cursor frozen)   Two fingers up + move hand up/down = scroll\n"
                "  Three fingers or horns + fast swipe = shortcuts (see config/gestures.json)\n");

    bool enabled = false, f8Held = false, f7Held = false;
    bool wasModal = false;
    double lostFor = 0, flashFor = 0;
    std::string flash;
    cv::Mat frame;
    auto last = Clock::now();

    while (cam.read(frame)) {
        const auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        dt = std::min(std::max(dt, 1e-3), 0.1);
        flashFor = std::max(0.0, flashFor - dt);

        cv::flip(frame, frame, 1);  // mirror: moving your hand right moves the cursor right
        const double aspect = double(frame.cols) / frame.rows;

        // Global hotkeys.
        const bool f8 = hollow::input::isKeyDown(hollow::input::kKeyF8);
        if (f8 && !f8Held) {
            enabled = !enabled;
            apply(clicks.releaseAll());  // never leave a button held across a toggle
            cursor.reset();
            engine.reset();
            tracker.reset();
        }
        f8Held = f8;
        const bool f7 = hollow::input::isKeyDown(hollow::input::kKeyF7);
        if (f7 && !f7Held) {
            apply(clicks.releaseAll());
            if (loadSettings(configPath, settings)) {
                cursor = g::CursorMapper(settings.cursor);
                clicks = g::ClickController(settings.click);
                engine = g::GestureEngine(settings);
                flash = "config reloaded";
            } else {
                flash = "config NOT reloaded (see console)";
            }
            flashFor = 2.0;
        }
        f7Held = f7;
        if (hollow::input::isKeyDown(hollow::input::kKeyF9)) break;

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

        const auto out = engine.update(hand ? &*hand : nullptr, aspect, dt);
        if (wasModal && !out.modal) cursor.reset();  // no glide when the "mouse" is set back down
        wasModal = out.modal;

        if (enabled) {
            apply(clicks.update(hand.has_value(), rIndex, rMiddle, out.modal, dt));
            if (hand && !out.modal) {
                const auto& p = (*hand)[cc.landmark];
                const auto [x, y] = cursor.map(p.x, p.y, dt, screen.w, screen.h);
                hollow::input::moveAbs(x, y);
            }
            if (out.scroll != 0) hollow::input::scroll(out.scroll);
            for (const auto& b : out.triggered) {
                hollow::input::sendChord(b.keys);
                flash = std::string("swipe ") + hollow::settings::directionName(b.dir) + " -> " + b.label;
                flashFor = 1.5;
            }
        }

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
        if (flashFor > 0)
            cv::putText(frame, flash, {10, frame.rows - 14}, cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 220, 255}, 2);

        cv::imshow("hollow", frame);
        if (cv::waitKey(1) == 27) break;  // Esc
    }

    apply(clicks.releaseAll());  // quit/camera loss must not leave a button held
    return 0;
}
