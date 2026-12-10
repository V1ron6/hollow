#pragma once
#include <cmath>

#include "core/hand.h"

namespace hollow::gesture {

// All distances are measured in "frame height" units with x scaled by the frame aspect (w/h),
// so a 640x480 frame is not anisotropic. Pinch is normalized by palm size, which makes it
// independent of how far the hand is from the camera.

inline double dist(const Landmark& a, const Landmark& b, double aspect) {
    const double dx = (double(a.x) - b.x) * aspect, dy = double(a.y) - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

inline double palmSize(const Hand& h, double aspect) { return dist(h[lm::Wrist], h[lm::MiddleMcp], aspect); }

// Thumb tip to the given fingertip, in palm lengths. Small = pinched (~0.1-0.2), open hand is > 0.6.
inline double pinchRatio(const Hand& h, int fingertip, double aspect) {
    const double p = palmSize(h, aspect);
    return p > 1e-6 ? dist(h[lm::ThumbTip], h[fingertip], aspect) / p : 1e9;
}

// Fist: all four fingers curled, i.e. each tip is barely farther from the wrist than its knuckle.
// Extended fingers measure ~1.8-2.0, curled ones ~0.8-1.1.
inline bool isFist(const Hand& h, double aspect, double maxTipToKnuckle = 1.25) {
    static constexpr int mcp[] = {lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    static constexpr int tip[] = {lm::IndexTip, lm::MiddleTip, lm::RingTip, lm::PinkyTip};
    for (int i = 0; i < 4; ++i) {
        const double m = dist(h[lm::Wrist], h[mcp[i]], aspect);
        const double t = dist(h[lm::Wrist], h[tip[i]], aspect);
        if (m < 1e-6 || t / m > maxTipToKnuckle) return false;
    }
    return true;
}

}  // namespace hollow::gesture
