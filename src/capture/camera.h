#pragma once
#include <opencv2/videoio.hpp>

namespace hollow::capture {

class Camera {
public:
    explicit Camera(int index = 0, int w = 640, int h = 480, int fps = 60) : cap_(index, cv::CAP_DSHOW) {
        cap_.set(cv::CAP_PROP_FRAME_WIDTH, w);
        cap_.set(cv::CAP_PROP_FRAME_HEIGHT, h);
        cap_.set(cv::CAP_PROP_FPS, fps);
        cap_.set(cv::CAP_PROP_BUFFERSIZE, 1);
    }
    bool ok() const { return cap_.isOpened(); }
    bool read(cv::Mat& frame) { return cap_.read(frame); }

private:
    cv::VideoCapture cap_;
};

}  // namespace hollow::capture
