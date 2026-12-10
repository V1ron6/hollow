#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include "core/hand.h"

namespace hollow::vision {

using hollow::Hand;
using hollow::Landmark;

// MediaPipe BlazePalm + hand landmark models (ONNX, via OpenCV DNN).
// Port of opencv_zoo's mp_palmdet.py / mp_handpose.py, single hand.
class HandTracker {
public:
    // Throws cv::Exception if a model cannot be loaded.
    HandTracker(const std::string& palmModelPath, const std::string& landmarkModelPath);

    // nullopt = no hand found. Frame is BGR (any size).
    std::optional<Hand> track(const cv::Mat& bgrFrame);

    double lastPalmMs() const { return palmMs_; }
    double lastLandmarkMs() const { return landmarkMs_; }

private:
    struct Palm {
        cv::Point2f box[2];  // top-left, bottom-right (frame pixels)
        cv::Point2f lm[7];   // palm landmarks (frame pixels)
        float score;
    };
    std::optional<Palm> detectPalm(const cv::Mat& bgr);
    std::optional<Hand> detectLandmarks(const cv::Mat& bgr, const Palm& palm);

    cv::dnn::Net palmNet_, handNet_;
    std::vector<std::string> palmOuts_, handOuts_;
    double palmMs_ = 0, landmarkMs_ = 0;
};

}  // namespace hollow::vision
