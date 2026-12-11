#pragma once
#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

#include "core/hand.h"
#include "gesture/hand_features.h"
#include "gesture/poses.h"
#include "settings/settings.h"

namespace hollow::gesture {

struct EngineOutput {
    Pose pose = Pose::None;  // debounced pose currently held (only poses that are in use)
    bool modal = false;      // a pose is held: freeze the cursor and block new clicks
    int scroll = 0;          // mouse wheel units to send this frame (120 = one notch)
    std::vector<settings::Binding> triggered;  // swipes completed this frame
};

// Pose recognition (debounced) + scroll + swipe detection. No OS or OpenCV dependencies.
class GestureEngine {
public:
    explicit GestureEngine(settings::Settings s = settings::defaults()) : s_(std::move(s)) {
        used_[int(Pose::Fist)] = true;  // the fist is always the clutch
        if (s_.scroll.enabled) used_[int(s_.scroll.pose)] = true;
        for (const auto& b : s_.bindings) used_[int(b.pose)] = true;
    }

    // hand == nullptr when no hand is visible. dt in seconds.
    EngineOutput update(const Hand* hand, double aspect, double dt) {
        EngineOutput out;
        t_ += dt;
        cooldown_ = std::max(0.0, cooldown_ - dt);

        Pose raw = Pose::None;
        if (hand) {
            const int mask = fingerMask(*hand, aspect, {s_.poses.extendedMin, s_.poses.curledMax});
            raw = poseFromMask(mask);
            if (!used_[int(raw)]) raw = Pose::None;
        }
        debounce(raw);
        out.pose = stable_;
        out.modal = stable_ != Pose::None;

        if (!hand || stable_ == Pose::None) {
            hist_.clear();
            havePrev_ = false;
            return out;
        }
        const Landmark c = palmCenter(*hand);
        const double size = palmSize(*hand, aspect);
        if (size < 1e-6) return out;

        // Scroll: vertical hand travel while the scroll pose is held.
        if (s_.scroll.enabled && stable_ == s_.scroll.pose) {
            if (havePrev_) {
                const double d = (double(c.y) - prevY_) / size;  // palm lengths, + = hand moved down
                if (std::fabs(d) >= s_.scroll.deadzone) {
                    scrollAccum_ += (s_.scroll.invert ? 1.0 : -1.0) * d * s_.scroll.gain;
                    const int units = int(scrollAccum_);  // truncates toward zero
                    out.scroll = units;
                    scrollAccum_ -= units;
                }
            }
            prevY_ = c.y;
            havePrev_ = true;
        }

        // Swipe: fast, mostly-straight hand motion while a bound pose is held.
        if (hasBinding(stable_)) {
            hist_.push_back({t_, double(c.x) * aspect, double(c.y)});
            while (!hist_.empty() && t_ - hist_.front().t > s_.swipe.maxTime) hist_.pop_front();
            if (cooldown_ <= 0 && hist_.size() >= 2) {
                const Sample& a = hist_.front();
                const Sample& b = hist_.back();
                const double el = b.t - a.t;
                const double dx = (b.x - a.x) / size, dy = (b.y - a.y) / size;
                const double ax = std::fabs(dx), ay = std::fabs(dy);
                const double major = std::max(ax, ay), minor = std::min(ax, ay);
                if (el >= 0.08 && major >= s_.swipe.minDistance && major / el >= s_.swipe.minSpeed &&
                    major >= s_.swipe.dominance * minor) {
                    const settings::Direction dir = ax > ay ? (dx < 0 ? settings::Direction::Left : settings::Direction::Right)
                                                            : (dy < 0 ? settings::Direction::Up : settings::Direction::Down);
                    for (const auto& bind : s_.bindings) {
                        if (bind.pose == stable_ && bind.dir == dir) {
                            out.triggered.push_back(bind);
                            cooldown_ = s_.swipe.cooldown;  // also swallows the hand's return stroke
                            hist_.clear();
                            break;
                        }
                    }
                }
            }
        }
        return out;
    }

    void reset() {
        stable_ = cand_ = Pose::None;
        candCount_ = 0;
        cooldown_ = scrollAccum_ = 0;
        hist_.clear();
        havePrev_ = false;
    }

    const settings::Settings& settings() const { return s_; }

private:
    struct Sample { double t, x, y; };

    bool hasBinding(Pose p) const {
        for (const auto& b : s_.bindings)
            if (b.pose == p) return true;
        return false;
    }

    void debounce(Pose raw) {
        if (raw == stable_) { cand_ = stable_; candCount_ = 0; return; }
        if (raw == cand_) ++candCount_;
        else { cand_ = raw; candCount_ = 1; }
        if (candCount_ >= s_.poses.frames) {
            stable_ = raw;
            candCount_ = 0;
            hist_.clear();       // start motion tracking fresh in the new pose
            havePrev_ = false;
            scrollAccum_ = 0;
        }
    }

    settings::Settings s_;
    bool used_[kPoseCount] = {};
    Pose stable_ = Pose::None, cand_ = Pose::None;
    int candCount_ = 0;
    double t_ = 0, cooldown_ = 0, prevY_ = 0, scrollAccum_ = 0;
    bool havePrev_ = false;
    std::deque<Sample> hist_;
};

}  // namespace hollow::gesture
