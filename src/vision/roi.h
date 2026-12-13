#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace hollow::vision {

// Hand region-of-interest geometry (no OpenCV, unit-testable). Same scheme as MediaPipe:
// a square, rotated so the hand points "up" (wrist -> middle knuckle), warped to the model input.
// Unlike clipping a crop to the frame, the square may extend past the frame border (filled with
// black), so a hand that is partly out of view keeps its proportions.

struct Vec2 { double x, y; };

struct Roi {
    double cx, cy;  // centre in frame pixels
    double size;    // side length in frame pixels
    double rot;     // radians, clockwise-positive in image coordinates; 0 = hand pointing up
};

inline constexpr double kPi = 3.14159265358979323846;

// Rotation that makes start->end point up, normalized to (-pi, pi].
inline double rotationFrom(Vec2 start, Vec2 end) {
    double r = kPi / 2 - std::atan2(-(end.y - start.y), end.x - start.x);
    return r - 2 * kPi * std::floor((r + kPi) / (2 * kPi));
}

struct Tuning {
    double palmScale = 3.0;       // ROI side = palm box long side * this
    double palmShiftY = -0.5;     // move the centre toward the fingers by this * box height
    double trackScale = 2.0;      // ROI side = landmark extent long side * this
    double trackShiftY = -0.1;
};

// ROI from a palm detection: box (x1,y1,x2,y2) plus wrist and middle-knuckle palm landmarks.
inline Roi roiFromPalm(const std::array<double, 4>& box, Vec2 wrist, Vec2 middleMcp, const Tuning& t = {}) {
    const double rot = rotationFrom(wrist, middleMcp);
    const double w = box[2] - box[0], h = box[3] - box[1];
    return {(box[0] + box[2]) / 2 - t.palmShiftY * h * std::sin(rot),
            (box[1] + box[3]) / 2 + t.palmShiftY * h * std::cos(rot),
            std::max(w, h) * t.palmScale, rot};
}

// ROI for the next frame from this frame's 21 landmarks (frame pixels): follow the hand
// instead of detecting it again.
inline Roi roiFromLandmarks(const std::array<Vec2, 21>& L, const Tuning& t = {}) {
    const double rot = rotationFrom(L[0], L[9]);
    const double c = std::cos(rot), s = std::sin(rot);
    // hand axes: right = (c, s), down = (-s, c)
    double amin = 1e300, amax = -1e300, bmin = 1e300, bmax = -1e300;
    for (const auto& p : L) {
        const double dx = p.x - L[0].x, dy = p.y - L[0].y;
        const double a = dx * c + dy * s, b = -dx * s + dy * c;
        amin = std::min(amin, a); amax = std::max(amax, a);
        bmin = std::min(bmin, b); bmax = std::max(bmax, b);
    }
    const double ac = (amin + amax) / 2, bc = (bmin + bmax) / 2 + t.trackShiftY * (bmax - bmin);
    return {L[0].x + ac * c - bc * s, L[0].y + ac * s + bc * c, std::max(amax - amin, bmax - bmin) * t.trackScale, rot};
}

// 2x3 affine mapping output-image pixels (0..out) to frame pixels. Use with cv::WARP_INVERSE_MAP.
// Row-major: x = m[0]*u + m[1]*v + m[2], y = m[3]*u + m[4]*v + m[5].
inline std::array<double, 6> roiMatrix(const Roi& r, int out) {
    const double k = r.size / out, c = std::cos(r.rot), s = std::sin(r.rot), h = out / 2.0;
    return {k * c, -k * s, r.cx - h * k * c + h * k * s,
            k * s, k * c,  r.cy - h * k * s - h * k * c};
}

inline Vec2 apply(const std::array<double, 6>& m, double u, double v) {
    return {m[0] * u + m[1] * v + m[2], m[3] * u + m[4] * v + m[5]};
}

// Palm length (wrist -> middle-finger knuckle) in pixels.
inline double palmLength(const std::array<Vec2, 21>& L) { return std::hypot(L[9].x - L[0].x, L[9].y - L[0].y); }

// A hand does not change size by half or double between two frames. When tracking from the last
// frame's crop, a result that does so is the model latching onto something else: reject it.
inline bool plausibleStep(const std::array<Vec2, 21>& prev, const std::array<Vec2, 21>& cur) {
    const double a = palmLength(prev), b = palmLength(cur);
    if (!(a > 1e-6) || !(b > 1e-6) || !std::isfinite(a) || !std::isfinite(b)) return false;
    const double ratio = b / a;
    return ratio >= 0.5 && ratio <= 2.0;
}

inline bool valid(const Roi& r, int frameW, int frameH) {
    return std::isfinite(r.cx) && std::isfinite(r.cy) && std::isfinite(r.size) && std::isfinite(r.rot) &&
           r.size >= 16 && r.size <= 4.0 * std::max(frameW, frameH);
}

}  // namespace hollow::vision
