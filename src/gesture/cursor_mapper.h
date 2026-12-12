#pragma once
#include <algorithm>
#include <utility>

#include "gesture/one_euro.h"

namespace hollow::gesture {

struct CursorConfig {
    // Index knuckle: it does not move when you pinch, so clicking does not shift the cursor.
    // Use 8 (index fingertip) to follow the tip instead.
    int landmark = 5;
    // Active region of the camera frame (normalized) mapped to the whole screen.
    // Reaching the screen edges then needs only a comfortable hand movement.
    float x0 = 0.10f, y0 = 0.10f, x1 = 0.90f, y1 = 0.90f;
    // Which screen the cursor covers: 1 = primary, 2.. = other monitors, -1 = all monitors together.
    int monitor = 1;
    double minCutoff = 1.0;  // Hz, jitter suppression at rest
    double beta = 0.02;      // speed coefficient, lag reduction when moving (screen px/s)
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
        return {std::clamp(int(sx + 0.5), 0, screenW - 1), std::clamp(int(sy + 0.5), 0, screenH - 1)};
    }

    void reset() { fx_.reset(); fy_.reset(); }
    const CursorConfig& config() const { return cfg_; }

private:
    static double clamp01(double x) { return std::min(1.0, std::max(0.0, x)); }
    CursorConfig cfg_;
    OneEuro fx_, fy_;
};

}  // namespace hollow::gesture
