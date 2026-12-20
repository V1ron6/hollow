#pragma once
#include <cmath>
#include <deque>

namespace hollow::gesture {

// Keeps the cursor where you aimed while you click or change hand shape.
// Closing the fingers for a pinch (or forming a fist / two fingers) nudges the hand, and the pose or
// click is only confirmed a few frames later, so the cursor would drift off target first. When a
// "hold" starts, the cursor goes back to where it was `lookback` seconds earlier and stays there:
//   - approach of a pinch / a pose being formed: held until it is over
//   - after the button goes down: held until the hand really moves (drag slop), then it drags
//   - after it ends: held a moment longer (the fingers opening also nudges the hand)
// No OS or vision dependencies.
class AnchorHold {
public:
    struct Config {
        bool enabled = true;
        double lookback = 0.12;     // seconds to rewind when a hold starts
        double releaseHold = 0.08;  // seconds to keep holding after the hold ends
        double slop = 0.02;         // frame heights the hand must move, button down, to start a drag
    };
    struct Result {
        float x = 0, y = 0;
        bool held = false;
    };

    AnchorHold() = default;
    explicit AnchorHold(Config c) : c_(c) {}

    // x, y: the (guarded) cursor point. hold: pinch approaching or pose changing or button down.
    // pressed: a mouse button is currently down.
    Result update(float x, float y, double dt, double aspect, bool hold, bool pressed) {
        t_ += dt;
        hist_.push_back({t_, x, y});
        while (hist_.size() > 1 && hist_.front().t < t_ - 1.0) hist_.pop_front();
        if (!c_.enabled) return {x, y, false};

        switch (state_) {
            case State::Free:
                if (hold) {
                    state_ = State::Frozen;
                    release_ = 0;
                    pickAnchor();
                    return {ax_, ay_, true};
                }
                return {x, y, false};
            case State::Frozen:
                if (hold) {
                    release_ = 0;
                    if (pressed && std::hypot((x - ax_) * aspect, y - ay_) > c_.slop) {
                        state_ = State::Dragging;
                        return {x, y, false};
                    }
                    return {ax_, ay_, true};
                }
                release_ += dt;
                if (release_ >= c_.releaseHold) { state_ = State::Free; return {x, y, false}; }
                return {ax_, ay_, true};
            case State::Dragging:
                if (!hold) state_ = State::Free;
                return {x, y, false};
        }
        return {x, y, false};
    }

    void reset() { state_ = State::Free; hist_.clear(); release_ = 0; }
    bool holding() const { return state_ == State::Frozen; }

private:
    enum class State { Free, Frozen, Dragging };
    struct Sample { double t, x, y; };

    void pickAnchor() {
        // oldest sample that is still within the lookback window (the newest one if history is short)
        const double want = t_ - c_.lookback;
        const Sample* pick = &hist_.back();
        for (const auto& s : hist_)
            if (s.t >= want) { pick = &s; break; }
        ax_ = float(pick->x);
        ay_ = float(pick->y);
    }

    Config c_;
    State state_ = State::Free;
    std::deque<Sample> hist_;
    double t_ = 0, release_ = 0;
    float ax_ = 0, ay_ = 0;
};

}  // namespace hollow::gesture
