#pragma once
#include <algorithm>
#include <cmath>
#include <string>

namespace hollow::gesture {

struct CalibrationRegion { float x0, y0, x1, y1; };

// Two-step calibration: hold the cursor landmark still at the top-left, then the bottom-right of the
// area you want to use as "the whole screen". No OS or vision dependencies.
class Calibrator {
public:
    enum class State { TopLeft, BottomRight, Done, Failed };
    struct Config {
        double hold = 1.0;        // seconds the point must stay put
        double tolerance = 0.02;  // normalized frame units the point may wander
        double minSeparation = 0.15;  // second corner must be this far from the first
        double minSpan = 0.2;     // smallest accepted region (normalized)
    };

    Calibrator() = default;
    explicit Calibrator(Config c) : c_(c) {}

    // hasPoint=false when no hand is visible. x, y: normalized, mirrored frame.
    void update(bool hasPoint, float x, float y, double dt) {
        if (state_ == State::Done || state_ == State::Failed) return;
        if (!hasPoint) { restart(); return; }
        if (state_ == State::BottomRight && dist(x, y, first_x_, first_y_) < c_.minSeparation) { restart(); return; }
        if (!anchored_ || dist(x, y, ax_, ay_) > c_.tolerance) {
            anchored_ = true; ax_ = x; ay_ = y; sx_ = x; sy_ = y; n_ = 1; timer_ = 0;
            return;
        }
        sx_ += x; sy_ += y; ++n_;
        timer_ += dt;
        if (timer_ < c_.hold) return;
        const float cx = float(sx_ / n_), cy = float(sy_ / n_);
        if (state_ == State::TopLeft) {
            first_x_ = cx; first_y_ = cy;
            state_ = State::BottomRight;
            restart();
        } else {
            region_ = {first_x_, first_y_, cx, cy};
            if (region_.x1 - region_.x0 < c_.minSpan || region_.y1 - region_.y0 < c_.minSpan) {
                error_ = "bottom-right must be right of and below top-left (and at least 20% of the frame apart)";
                state_ = State::Failed;
            } else {
                region_.x0 = clamp01(region_.x0); region_.y0 = clamp01(region_.y0);
                region_.x1 = clamp01(region_.x1); region_.y1 = clamp01(region_.y1);
                state_ = State::Done;
            }
        }
    }

    State state() const { return state_; }
    double progress() const { return anchored_ ? std::min(1.0, timer_ / c_.hold) : 0.0; }
    const CalibrationRegion& region() const { return region_; }
    const std::string& error() const { return error_; }
    bool hasFirst() const { return state_ != State::TopLeft; }
    float firstX() const { return first_x_; }
    float firstY() const { return first_y_; }

private:
    static double dist(double ax, double ay, double bx, double by) { return std::hypot(ax - bx, ay - by); }
    static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
    void restart() { anchored_ = false; timer_ = 0; n_ = 0; }

    Config c_;
    State state_ = State::TopLeft;
    bool anchored_ = false;
    double ax_ = 0, ay_ = 0, sx_ = 0, sy_ = 0, timer_ = 0;
    int n_ = 0;
    float first_x_ = 0, first_y_ = 0;
    CalibrationRegion region_{0, 0, 1, 1};
    std::string error_;
};

}  // namespace hollow::gesture
