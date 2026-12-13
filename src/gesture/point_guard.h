#pragma once
#include <cmath>

namespace hollow::gesture {

// Protects the cursor from teleporting. The hand model sometimes snaps to a wrong spot for a few
// frames (another hand, a face, a poster) or reappears somewhere else after being lost. Real hands
// have a top speed; a point that "moves" faster than that is held until it stays put for a few
// frames, and a hand that (re)appears must stay in one place before it may move the cursor.
// No OS or vision dependencies.
class PointGuard {
public:
    struct Config {
        bool enabled = true;
        double maxSpeed = 4.0;     // fastest believable hand movement, in frame heights per second
        double margin = 0.02;      // extra allowance per frame for landmark jitter (frame heights)
        int acquireFrames = 4;     // a new hand must stay put this long before it controls the cursor
        int relockFrames = 4;      // a big jump must persist this long before it is accepted
        double keepLockSec = 0.25; // shorter dropouts keep the lock (no re-acquire delay)
    };
    struct Result {
        bool valid = false;     // x, y may be used
        float x = 0, y = 0;
        bool relocked = false;  // the position jumped on purpose: reset smoothing so it does not glide
    };

    PointGuard() = default;
    explicit PointGuard(Config c) : c_(c) {}

    // x, y: normalized mirrored frame coordinates. aspect = frame width / height.
    Result update(bool has, float x, float y, double dt, double aspect) {
        Result r;
        if (!c_.enabled) {
            r.valid = has; r.x = x; r.y = y;
            return r;
        }
        if (!has) {
            gap_ += dt;
            pending_ = 0;
            if (gap_ > c_.keepLockSec) { locked_ = false; streak_ = 0; }
            return r;
        }
        const double gap = gap_;
        gap_ = 0;
        if (!locked_) {
            const double step = c_.maxSpeed * (dt + gap) + c_.margin;
            if (streak_ == 0 || dist(x, y, px_, py_, aspect) > step) streak_ = 1;
            else ++streak_;
            px_ = x; py_ = y;
            if (streak_ >= c_.acquireFrames) {
                locked_ = true; lx_ = x; ly_ = y; pending_ = 0;
                r.valid = true; r.x = lx_; r.y = ly_; r.relocked = true;
            }
            return r;
        }
        const double step = c_.maxSpeed * (dt + gap) + c_.margin;
        if (dist(x, y, lx_, ly_, aspect) <= step) {
            lx_ = x; ly_ = y; pending_ = 0;
        } else {
            if (pending_ > 0 && dist(x, y, cx_, cy_, aspect) <= step) ++pending_;
            else { pending_ = 1; }
            cx_ = x; cy_ = y;
            if (pending_ >= c_.relockFrames) {
                lx_ = cx_; ly_ = cy_; pending_ = 0;
                r.relocked = true;
            }
        }
        r.valid = true; r.x = lx_; r.y = ly_;
        return r;
    }

    void reset() { locked_ = false; streak_ = pending_ = 0; gap_ = 0; }
    bool locked() const { return locked_; }

private:
    static double dist(double ax, double ay, double bx, double by, double aspect) {
        return std::hypot((ax - bx) * aspect, ay - by);
    }
    Config c_;
    bool locked_ = false;
    int streak_ = 0, pending_ = 0;
    double gap_ = 0;
    double px_ = 0, py_ = 0;  // previous candidate while acquiring
    double lx_ = 0, ly_ = 0;  // last accepted position
    double cx_ = 0, cy_ = 0;  // jump candidate
};

}  // namespace hollow::gesture
