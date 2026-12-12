#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include "core/hand.h"
#include "vision/roi.h"

namespace hollow::vision {

using hollow::Hand;
using hollow::Landmark;

// MediaPipe BlazePalm + hand landmark models (ONNX, via OpenCV DNN), single hand.
// Palm detection finds the hand; afterwards the previous landmarks define the next frame's crop
// (no re-detection) until confidence drops. The crop is a rotated square that may extend past the
// frame border, so a partly visible hand keeps its proportions.
class HandTracker {
public:
    // Throws cv::Exception if a model cannot be loaded.
    HandTracker(const std::string& palmModelPath, const std::string& landmarkModelPath);

    // nullopt = no hand found. Frame is BGR (any size).
    std::optional<Hand> track(const cv::Mat& bgrFrame);

    double lastPalmMs() const { return palmMs_; }
    double lastLandmarkMs() const { return landmarkMs_; }
    bool tracking() const { return tracking_; }  // true: following the hand, palm detection skipped
    void reset() { tracking_ = false; }

private:
    struct Palm {
        cv::Point2f box[2];  // top-left, bottom-right (frame pixels)
        cv::Point2f lm[7];   // palm landmarks (frame pixels)
        float score;
    };
    std::optional<Palm> detectPalm(const cv::Mat& bgr);
    // Warp the ROI to the model input, run the landmark model, map back to frame pixels.
    std::optional<std::array<Landmark, 21>> runRoi(const cv::Mat& bgr, const Roi& roi, float minConf);

    cv::dnn::Net palmNet_, handNet_;
    std::vector<std::string> palmOuts_, handOuts_;
    double palmMs_ = 0, landmarkMs_ = 0;
    bool tracking_ = false;
    std::array<Vec2, 21> prev_{};  // last landmarks in frame pixels (valid while tracking_)
};

}  // namespace hollow::vision
