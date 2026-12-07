// Hollow - stage 0: webcam preview. Inference and cursor control come next.
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <cstdio>

#include "capture/camera.h"

int main() {
    hollow::capture::Camera cam;
    if (!cam.ok()) { std::fprintf(stderr, "Camera not available\n"); return 1; }

    cv::Mat frame;
    auto last = std::chrono::steady_clock::now();
    while (cam.read(frame)) {
        cv::flip(frame, frame, 1);  // mirror so movement feels natural

        // TODO(stage 0): tracker.track(frame) -> draw 21 landmarks
        // TODO(stage 1): fingertip -> OneEuro -> input::moveAbs

        auto now = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(now - last).count();
        last = now;
        cv::putText(frame, cv::format("%.1f ms", ms), {10, 24}, cv::FONT_HERSHEY_SIMPLEX, 0.7, {255, 255, 255}, 2);

        cv::imshow("hollow", frame);
        if (cv::waitKey(1) == 27) break;  // Esc
    }
    return 0;
}
