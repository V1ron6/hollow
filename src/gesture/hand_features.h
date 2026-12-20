#pragma once
#include <cmath>

#include "core/hand.h"
#include "gesture/cursor_mapper.h"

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

struct FingerThresholds {
    double extendedMin = 1.5;  // tip/knuckle distance from wrist at or above this = extended
    double curledMax = 1.25;   // at or below this = curled; in between is ambiguous
};

// Bitmask of extended fingers (bit0 index .. bit3 pinky), or -1 if any finger is ambiguous.
// Rejecting the in-between zone keeps a relaxed hand (which is mid-curl) from triggering poses.
inline int fingerMask(const Hand& h, double aspect, FingerThresholds t = {}) {
    static constexpr int mcp[] = {lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    static constexpr int tip[] = {lm::IndexTip, lm::MiddleTip, lm::RingTip, lm::PinkyTip};
    int mask = 0;
    for (int i = 0; i < 4; ++i) {
        const double m = dist(h[lm::Wrist], h[mcp[i]], aspect);
        if (m < 1e-6) return -1;
        const double r = dist(h[lm::Wrist], h[tip[i]], aspect) / m;
        if (r >= t.extendedMin) mask |= 1 << i;
        else if (r > t.curledMax) return -1;
    }
    return mask;
}

// Mean of wrist and the four knuckles: a stable "hand position" that ignores finger motion.
inline Landmark palmCenter(const Hand& h) {
    static constexpr int ids[] = {lm::Wrist, lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    float x = 0, y = 0;
    for (int i : ids) { x += h[i].x; y += h[i].y; }
    return {x / 5.f, y / 5.f, 0.f};
}

// Mean of the four knuckles only (no wrist): steadier than one landmark, and it does not move when
// the fingers close for a pinch.
inline Landmark knuckleCenter(const Hand& h) {
    static constexpr int ids[] = {lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    float x = 0, y = 0;
    for (int i : ids) { x += h[i].x; y += h[i].y; }
    return {x / 4.f, y / 4.f, 0.f};
}

// The point that drives the cursor: a landmark index, or kPalmAnchor (-1) for the knuckle average.
inline Landmark cursorPoint(const Hand& h, int anchor) {
    return anchor == kPalmAnchor ? knuckleCenter(h) : h[size_t(anchor)];
}

}  // namespace hollow::gesture
