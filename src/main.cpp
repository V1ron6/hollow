// Hollow - stages 0-2: webcam -> hand landmarks -> cursor, click, drag.
#include <opencv2/core/utility.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "capture/camera.h"
#include "gesture/cursor_mapper.h"
#include "gesture/hand_features.h"
#include "gesture/pinch.h"
#include "input/mouse.h"
#include "input/system.h"
#include "vision/hand_tracker.h"

namespace fs = std::filesystem;
namespace g = hollow::gesture;
using Clock = std::chrono::steady_clock;

static fs::path findModelsDir(const char* argv0) {
    const fs::path exeDir = fs::absolute(fs::path(argv0)).parent_path();
    for (const fs::path& c : {exeDir / "models", fs::path("models"), exeDir / ".." / ".." / "models"})
        if (fs::exists(c / "palm_detection_mediapipe_2023feb.onnx")) return c;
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

int main(int, char** argv) {
    const fs::path models = findModelsDir(argv[0]);
    if (models.empty()) { std::fprintf(stderr, "models/ folder not found next to the exe\n"); return 1; }

    hollow::capture::Camera cam;
    if (!cam.ok()) { std::fprintf(stderr, "Camera not available\n"); return 1; }

    hollow::vision::HandTracker tracker((models / "palm_detection_mediapipe_2023feb.onnx").string(),
                                        (models / "handpose_estimation_mediapipe_2023feb.onnx").string());
    g::CursorMapper cursor;
    g::ClickController clicks;
    g::Debounce clutchDebounce(3, 3);
    const auto& cc = cursor.config();
    const auto screen = hollow::input::screenSize();

    std::printf("Hollow\n"
                "  F8  toggle control (starts PAUSED)     F9 / Esc  quit\n"
                "  Pinch thumb+index = left click / drag   Pinch thumb+middle = right click\n"
                "  Fist = clutch (cursor frozen, like lifting a mouse)\n");

    bool enabled = false, f8Held = false, wasClutch = false;
    double lostFor = 0;
    cv::Mat frame;
    auto last = Clock::now();

    while (cam.read(frame)) {
        const auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        dt = std::min(std::max(dt, 1e-3), 0.1);

        cv::flip(frame, frame, 1);  // mirror: moving your hand right moves the cursor right
        const double aspect = double(frame.cols) / frame.rows;

        // Hotkeys (global).
        const bool f8 = hollow::input::isKeyDown(hollow::input::kKeyF8);
        if (f8 && !f8Held) {
            enabled = !enabled;
            apply(clicks.releaseAll());  // never leave a button held across a toggle
            cursor.reset();
            clutchDebounce.reset();
        }
        f8Held = f8;
        if (hollow::input::isKeyDown(hollow::input::kKeyF9)) break;

        const auto hand = tracker.track(frame);

        double rIndex = 1e9, rMiddle = 1e9;
        bool fist = false;
        if (hand) {
            lostFor = 0;
            rIndex = g::pinchRatio(*hand, hollow::lm::IndexTip, aspect);
            rMiddle = g::pinchRatio(*hand, hollow::lm::MiddleTip, aspect);
            fist = g::isFist(*hand, aspect);
        } else {
            lostFor += dt;
            if (lostFor > 0.3) cursor.reset();  // re-acquire without a smoothing jump
        }
        const bool clutch = clutchDebounce.update(fist);
        if (wasClutch && !clutch) cursor.reset();  // no glide when the "mouse" is set back down
        wasClutch = clutch;

        if (enabled) {
            apply(clicks.update(hand.has_value(), rIndex, rMiddle, clutch, dt));
            if (hand && !clutch) {
                const auto& p = (*hand)[cc.landmark];
                const auto [x, y] = cursor.map(p.x, p.y, dt, screen.w, screen.h);
                hollow::input::moveAbs(x, y);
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
        cv::putText(frame, cv::format("%s | %.1f ms", enabled ? "CONTROL ON" : "PAUSED (F8)", total), {10, 24},
                    cv::FONT_HERSHEY_SIMPLEX, 0.55, enabled ? cv::Scalar(80, 255, 80) : cv::Scalar(80, 80, 255), 2);
        cv::putText(frame,
                    cv::format("pinch idx %.2f mid %.2f  %s%s%s", rIndex > 100 ? 0.0 : rIndex, rMiddle > 100 ? 0.0 : rMiddle,
                               clicks.leftDown() ? "[LEFT] " : "", clicks.rightDown() ? "[RIGHT] " : "",
                               clutch ? "[CLUTCH]" : ""),
                    {10, 48}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {230, 230, 230}, 1);

        cv::imshow("hollow", frame);
        if (cv::waitKey(1) == 27) break;  // Esc
    }

    apply(clicks.releaseAll());  // quit/camera loss must not leave a button held
    return 0;
}
