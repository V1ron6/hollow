#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

#include "gesture/one_euro.h"

namespace hollow::gesture {

constexpr int kPalmAnchor = -1;  // CursorConfig::landmark value: average of the four knuckles

struct CursorConfig {
    // What the cursor follows: -1 = palm (average of the four knuckles, the steadiest), 5 = index knuckle,
    // 8 = index fingertip, or any landmark 0-20.
    int landmark = kPalmAnchor;
    // Rewind and hold the cursor while you click or change pose (see anchor_hold.h).
    bool holdClicks = true;
    // Active region of the camera frame (normalized) mapped to the whole screen.
    // Reaching the screen edges then needs only a comfortable hand movement.
    float x0 = 0.10f, y0 = 0.10f, x1 = 0.90f, y1 = 0.90f;
    // Which screen the cursor covers: 1 = primary, 2.. = other monitors, -1 = all monitors together.
    int monitor = 1;
    // Ignore hand movement smaller than this many screen pixels (steadier when the hand rests).
    double deadbandPx = 2.0;
    // Hold a point that "moves" faster than maxSpeed (frame heights per second) until it persists.
    bool jumpGuard = true;
    double maxSpeed = 4.0;
    double minCutoff = 0.6;  // Hz, jitter suppression at rest (lower = steadier)
    double beta = 0.012;      // speed coefficient, lag reduction when moving (screen px/s)
};

// Normalized (mirrored) frame coordinate -> smoothed screen pixel. No OS or vision deps.
class CursorMapper {
public:
    explicit CursorMapper(CursorConfig c = {}) : cfg_(c), fx_(c.minCutoff, c.beta), fy_(c.minCutoff, c.beta) {}

    // nx, ny: landmark in [0,1] of the mirrored frame. dt: seconds since last call.
    std::pair<int, int> map(float nx, float ny, double dt, int screenW, int screenH) {
        const double u = clamp01((nx - cfg_.x0) / (cfg_.x1 - cfg_.x0));
        const double v = clamp01((ny - cfg_.y0) / (cfg_.y1 - cfg_.y0));
        const double sx = fx_.filter(u * (screenW - 1), dt);
        const double sy = fy_.filter(v * (screenH - 1), dt);
        // Deadband: small wobbles around the last output do not move the cursor.
        if (haveLast_ && std::hypot(sx - lastX_, sy - lastY_) < cfg_.deadbandPx) return lastOut_;
        haveLast_ = true;
        lastX_ = sx; lastY_ = sy;
        lastOut_ = {std::clamp(int(sx + 0.5), 0, screenW - 1), std::clamp(int(sy + 0.5), 0, screenH - 1)};
        return lastOut_;
    }

    void reset() { fx_.reset(); fy_.reset(); haveLast_ = false; }
    const CursorConfig& config() const { return cfg_; }

private:
    static double clamp01(double x) { return std::min(1.0, std::max(0.0, x)); }
    CursorConfig cfg_;
    OneEuro fx_, fy_;
    bool haveLast_ = false;
    double lastX_ = 0, lastY_ = 0;
    std::pair<int, int> lastOut_{0, 0};
};

}  // namespace hollow::gesture
