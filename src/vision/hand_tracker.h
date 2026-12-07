#pragma once
#include <array>
#include <optional>
#include <opencv2/core.hpp>

namespace hollow::vision {

struct Landmark { float x, y, z; };  // x,y normalized to frame [0,1]
using Hand = std::array<Landmark, 21>;

// Stage 0 target: palm detection -> crop -> landmark model, via ONNX Runtime (DirectML).
class HandTracker {
public:
    HandTracker(const char* palmModelPath, const char* landmarkModelPath);
    std::optional<Hand> track(const cv::Mat& bgrFrame);  // nullopt = no hand
};

}  // namespace hollow::vision
