#pragma once
#include <vector>

namespace hollow::gesture {

// Boolean with frame-count hysteresis: needs N consecutive frames to flip on, M to flip off.
class Debounce {
public:
    explicit Debounce(int onFrames = 3, int offFrames = 3) : on_(onFrames), off_(offFrames) {}
    bool update(bool raw) {
        if (raw == state_) count_ = 0;
        else if (++count_ >= (raw ? on_ : off_)) { state_ = raw; count_ = 0; }
        return state_;
    }
    bool state() const { return state_; }
    void reset() { state_ = false; count_ = 0; }

private:
    int on_, off_, count_ = 0;
    bool state_ = false;
};

enum class Button { Left, Right };
struct ClickEvent { Button button; bool down; };

struct ClickConfig {
    double downBelow = 0.28;      // pinch ratio (palm lengths) that presses
    double upAbove = 0.42;        // ratio that releases (wider than downBelow: hysteresis)
    int downFrames = 2;           // consecutive frames to confirm a press (rejects one-frame blips)
    int upFrames = 2;
    double lostReleaseSec = 0.25; // hand lost this long while pressed -> release (never stick)
};

// Thumb+index pinch = left button (hold to drag). Thumb+middle pinch = right button.
// Only one button at a time; the tighter pinch wins. A clutch suppresses new presses.
class ClickController {
public:
    explicit ClickController(ClickConfig c = {}) : c_(c) {}

    // Call once per frame. Ratios are ignored when !handPresent. Returns button events to apply.
    std::vector<ClickEvent> update(bool handPresent, double rIndex, double rMiddle, bool clutch, double dt) {
        std::vector<ClickEvent> ev;
        if (!handPresent) {
            lost_ += dt;
            if (lost_ > c_.lostReleaseSec) releaseInto(ev);
            return ev;
        }
        lost_ = 0;
        const bool leftWant = !clutch && rIndex < c_.downBelow && (rMiddle >= c_.downBelow || rIndex <= rMiddle);
        const bool rightWant = !clutch && rMiddle < c_.downBelow && (rIndex >= c_.downBelow || rMiddle < rIndex);
        step(Button::Left, left_, leftWant, rIndex, right_.down, ev);
        step(Button::Right, right_, rightWant, rMiddle, left_.down, ev);
        return ev;
    }

    // Release anything held (toggle off, quit, hand lost).
    std::vector<ClickEvent> releaseAll() {
        std::vector<ClickEvent> ev;
        releaseInto(ev);
        return ev;
    }

    bool leftDown() const { return left_.down; }
    bool rightDown() const { return right_.down; }

private:
    struct State { bool down = false; int downCount = 0, upCount = 0; };

    void step(Button b, State& s, bool want, double ratio, bool otherDown, std::vector<ClickEvent>& ev) {
        if (!s.down) {
            s.upCount = 0;
            if (want && !otherDown) {
                if (++s.downCount >= c_.downFrames) { s.down = true; s.downCount = 0; ev.push_back({b, true}); }
            } else {
                s.downCount = 0;
            }
        } else {
            s.downCount = 0;
            if (ratio > c_.upAbove) {
                if (++s.upCount >= c_.upFrames) { s.down = false; s.upCount = 0; ev.push_back({b, false}); }
            } else {
                s.upCount = 0;
            }
        }
    }

    void releaseInto(std::vector<ClickEvent>& ev) {
        if (left_.down) ev.push_back({Button::Left, false});
        if (right_.down) ev.push_back({Button::Right, false});
        left_ = State{};
        right_ = State{};
    }

    ClickConfig c_;
    State left_, right_;
    double lost_ = 0;
};

}  // namespace hollow::gesture
