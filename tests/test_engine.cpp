// Gesture engine tests: pose debounce, scroll, swipe, cooldown (any OS, synthetic hands).
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>

#include "gesture/engine.h"

using namespace hollow;
using namespace hollow::gesture;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

static constexpr double DT = 1.0 / 30;
static constexpr double ASPECT = 1.0;

// Wrist (0.5,0.9)+offset, knuckles 0.3 above it (palm length 0.3). mask bit i = finger i extended.
// Extended tip is 0.6 from the wrist (ratio 2.0), curled 0.22 (ratio 0.73). halfCurl puts index at ratio 1.4.
static Hand makeHand(int mask, float dx = 0, float dy = 0, bool halfCurl = false) {
    Hand h;
    for (auto& l : h) l = {0.5f + dx, 0.5f + dy, 0.f};
    h[lm::Wrist] = {0.5f + dx, 0.9f + dy, 0};
    const int mcp[] = {lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    const int tip[] = {lm::IndexTip, lm::MiddleTip, lm::RingTip, lm::PinkyTip};
    for (int i = 0; i < 4; ++i) {
        const float x = 0.4f + 0.1f * i + dx;
        h[mcp[i]] = {x, 0.6f + dy, 0};
        const bool up = mask & (1 << i);
        h[tip[i]] = {x, (up ? 0.3f : 0.68f) + dy, 0};
    }
    if (halfCurl) h[lm::IndexTip] = {0.4f + dx, 0.48f + dy, 0};  // ratio 1.4: between curled and extended
    h[lm::ThumbTip] = {0.3f + dx, 0.5f + dy, 0};
    return h;
}

constexpr int TWO = 0b0011, THREE = 0b0111, HORNS = 0b1001, OPEN = 0b1111, POINT = 0b0001, FIST = 0;

static EngineOutput feed(GestureEngine& e, const Hand& h) { return e.update(&h, ASPECT, DT); }

static void holdPose(GestureEngine& e, int mask, int frames) {
    for (int i = 0; i < frames; ++i) feed(e, makeHand(mask));
}

static void testPoseDebounce() {
    GestureEngine e;
    CHECK(!feed(e, makeHand(FIST)).modal);  // frame 1
    CHECK(!feed(e, makeHand(FIST)).modal);  // frame 2
    auto o = feed(e, makeHand(FIST));       // frame 3 -> stable
    CHECK(o.modal && o.pose == Pose::Fist);
    // a one-frame glitch does not drop the pose
    CHECK(feed(e, makeHand(OPEN)).pose == Pose::Fist);
    CHECK(feed(e, makeHand(FIST)).pose == Pose::Fist);
    holdPose(e, OPEN, 3);
    CHECK(!feed(e, makeHand(OPEN)).modal);
}

static void testNaturalHandsAreNotPoses() {
    GestureEngine e;
    for (int m : {OPEN, POINT, 0b0010, 0b0100, 0b0101}) {
        holdPose(e, m, 6);
        CHECK(!feed(e, makeHand(m)).modal);
    }
    // a half-curled finger is ambiguous -> no pose even if the others match "two"
    for (int i = 0; i < 6; ++i) feed(e, makeHand(TWO, 0, 0, true));
    CHECK(!feed(e, makeHand(TWO, 0, 0, true)).modal);
}

static void testUnusedPoseIsIgnored() {
    auto s = settings::defaults();
    s.scroll.enabled = false;  // "two" is now unused
    GestureEngine e(s);
    holdPose(e, TWO, 6);
    CHECK(!feed(e, makeHand(TWO)).modal);
    holdPose(e, FIST, 3);
    CHECK(feed(e, makeHand(FIST)).modal);  // fist always works
}

static void testLostHandDropsPose() {
    GestureEngine e;
    holdPose(e, FIST, 4);
    EngineOutput o;
    for (int i = 0; i < 3; ++i) o = e.update(nullptr, ASPECT, DT);
    CHECK(!o.modal);
}

static int totalScroll(GestureEngine& e, int frames, float dyPerFrame) {
    int sum = 0;
    float y = 0;
    for (int i = 0; i < frames; ++i) {
        y += dyPerFrame;
        sum += feed(e, makeHand(TWO, 0, y)).scroll;
    }
    return sum;
}

static void testScrollDirectionAndMagnitude() {
    GestureEngine e;
    holdPose(e, TWO, 5);
    // 0.03/frame = 0.1 palm/frame; 10 frames = 1 palm = 600 units; hand down => negative (scroll down)
    const int down = totalScroll(e, 10, +0.03f);
    CHECK(down < -540 && down > -660);
    GestureEngine up;
    holdPose(up, TWO, 5);
    const int u = totalScroll(up, 10, -0.03f);
    CHECK(u > 540 && u < 660);
}

static void testScrollInvertAndDeadzone() {
    auto s = settings::defaults();
    s.scroll.invert = true;
    GestureEngine inv(s);
    holdPose(inv, TWO, 5);
    CHECK(totalScroll(inv, 10, +0.03f) > 0);

    GestureEngine jitter;
    holdPose(jitter, TWO, 5);
    CHECK(totalScroll(jitter, 30, 0.0005f) == 0);  // 0.0017 palm/frame < deadzone
}

static void testScrollOnlyInScrollPose() {
    GestureEngine e;
    holdPose(e, OPEN, 5);
    int sum = 0;
    float y = 0;
    for (int i = 0; i < 10; ++i) { y += 0.03f; sum += feed(e, makeHand(OPEN, 0, y)).scroll; }
    CHECK(sum == 0);
}

// Hold THREE still, then sweep horizontally by `dxPerFrame` for `frames`. Returns triggered labels.
static std::vector<std::string> sweep(GestureEngine& e, int mask, float dxPerFrame, int frames, float startX = 0, float dy = 0) {
    std::vector<std::string> fired;
    float x = startX, y = 0;
    for (int i = 0; i < frames; ++i) {
        x += dxPerFrame;
        y += dy;
        for (auto& b : feed(e, makeHand(mask, x, y)).triggered) fired.push_back(b.label);
    }
    return fired;
}

static void testSwipeLeftRightOnce() {
    GestureEngine e;
    holdPose(e, THREE, 6);
    // 0.05/frame = 0.167 palm/frame = 5 palm/s; 1 palm reached after ~6 frames
    auto f = sweep(e, THREE, -0.05f, 12);
    CHECK(f.size() == 1 && f[0] == "ctrl+win+left");

    GestureEngine r;
    holdPose(r, THREE, 6);
    f = sweep(r, THREE, +0.05f, 12);
    CHECK(f.size() == 1 && f[0] == "ctrl+win+right");
}

static void testSwipeUpDownAndHorns() {
    GestureEngine e;
    holdPose(e, THREE, 6);
    auto f = sweep(e, THREE, 0, 12, 0, -0.05f);
    CHECK(f.size() == 1 && f[0] == "win+tab");

    GestureEngine d;
    holdPose(d, THREE, 6);
    f = sweep(d, THREE, 0, 12, 0, +0.05f);
    CHECK(f.size() == 1 && f[0] == "win+d");

    GestureEngine h;
    holdPose(h, HORNS, 6);
    f = sweep(h, HORNS, +0.05f, 12);
    CHECK(f.size() == 1 && f[0] == "alt+tab");
}

static void testReturnStrokeBlockedByCooldown() {
    GestureEngine e;
    holdPose(e, THREE, 6);
    auto f = sweep(e, THREE, -0.05f, 12);
    CHECK(f.size() == 1);
    auto back = sweep(e, THREE, +0.05f, 12, -0.6f);  // hand returns right within 0.4 s < cooldown 0.8 s
    CHECK(back.empty());
}

static void testSecondSwipeAfterCooldown() {
    GestureEngine e;
    holdPose(e, THREE, 6);
    CHECK(sweep(e, THREE, -0.05f, 12).size() == 1);
    for (int i = 0; i < 30; ++i) feed(e, makeHand(THREE, -0.6f));  // rest 1 s
    CHECK(sweep(e, THREE, +0.05f, 12, -0.6f).size() == 1);
}

static void testSlowOrDiagonalOrShortIsNotASwipe() {
    GestureEngine slow;
    holdPose(slow, THREE, 6);
    CHECK(sweep(slow, THREE, -0.01f, 60).empty());  // 1 palm/s, spread over 2 s

    GestureEngine diag;
    holdPose(diag, THREE, 6);
    CHECK(sweep(diag, THREE, -0.04f, 12, 0, 0.035f).empty());  // dominance < 1.5

    GestureEngine tiny;
    holdPose(tiny, THREE, 6);
    CHECK(sweep(tiny, THREE, -0.03f, 4).empty());  // 0.4 palm, below 1.0
}

static void testNoSwipeWhileNotInBoundPose() {
    GestureEngine e;
    holdPose(e, OPEN, 6);
    CHECK(sweep(e, OPEN, -0.05f, 12).empty());  // plain hand motion (moving the cursor) never swipes
}

static void testPoseChangeMidMotionDoesNotCarryHistory() {
    GestureEngine e;
    holdPose(e, OPEN, 6);
    sweep(e, OPEN, -0.05f, 5);               // big motion before the pose is formed
    auto f = sweep(e, THREE, 0, 6, -0.25f);  // pose becomes stable while holding still
    CHECK(f.empty());
}

constexpr int PINKY = 0b1000, THREE_LOW = 0b1110;

// Feed `seconds` of a still pose; returns the launches seen and the max progress.
struct LaunchRun { int launches = 0; std::string label; double maxProgress = 0; };
static LaunchRun hold(GestureEngine& e, int mask, double seconds, LaunchRun r = {}) {
    for (double t = 0; t < seconds; t += DT) {
        const auto o = feed(e, makeHand(mask));
        if (o.launch) { ++r.launches; r.label = o.launch->label; }
        r.maxProgress = std::max(r.maxProgress, o.launchProgress);
    }
    return r;
}

static void testChangingFlag() {
    GestureEngine e;
    for (int i = 0; i < 5; ++i) CHECK(!feed(e, makeHand(OPEN)).changing);  // open hand is no pose: nothing changing
    auto o = feed(e, makeHand(PINKY));
    CHECK(o.changing && !o.modal);          // 1st frame of a new pose: forming
    o = feed(e, makeHand(PINKY));
    CHECK(o.changing && !o.modal);
    o = feed(e, makeHand(PINKY));           // 3rd frame: confirmed
    CHECK(!o.changing && o.modal);
    o = feed(e, makeHand(OPEN));
    CHECK(o.changing && o.modal);           // dropping the pose also counts
    for (int i = 0; i < 4; ++i) o = feed(e, makeHand(OPEN));
    CHECK(!o.changing && !o.modal);
}

static void testLaunchAfterDwell() {
    GestureEngine e;
    auto r = hold(e, PINKY, 0.8);  // pose debounce (0.1 s) + 0.7 s: still short of the 1.0 s dwell
    CHECK(r.launches == 0 && r.maxProgress > 0.5 && r.maxProgress < 1.0);
    r = hold(e, PINKY, 0.6, r);
    CHECK(r.launches == 1 && r.label == "Notepad");
}

static void testLaunchOncePerHoldAndCooldown() {
    GestureEngine e;
    auto r = hold(e, PINKY, 4.0);
    CHECK(r.launches == 1);              // holding longer does not relaunch
    hold(e, OPEN, 0.5);

    GestureEngine e2;
    r = hold(e2, PINKY, 1.3);            // fires at ~1.1 s
    CHECK(r.launches == 1);
    hold(e2, OPEN, 0.3);
    r = hold(e2, PINKY, 1.2);            // dwell completes ~1.6 s after the first launch: inside the 2 s cooldown
    CHECK(r.launches == 0);
    r = hold(e2, PINKY, 1.0, r);         // cooldown over, still holding: it launches now
    CHECK(r.launches == 1);
}

static void testLaunchAbortedByEarlyRelease() {
    GestureEngine e;
    auto r = hold(e, PINKY, 0.7);
    hold(e, OPEN, 0.5);
    r = hold(e, PINKY, 0.7);             // progress restarted, not accumulated
    CHECK(r.launches == 0);
}

static void testLaunchFreezesCursorAndNeedsHand() {
    GestureEngine e;
    hold(e, PINKY, 0.3);
    CHECK(feed(e, makeHand(PINKY)).modal);
    for (int i = 0; i < 40; ++i) e.update(nullptr, ASPECT, DT);  // hand gone
    CHECK(e.update(nullptr, ASPECT, DT).launchProgress == 0);
}

static void testLaunchDisabledPosesStayIdle() {
    settings::Settings s = settings::defaults();
    s.launch.apps.clear();
    GestureEngine e(s);
    auto r = hold(e, PINKY, 3.0);
    CHECK(r.launches == 0 && r.maxProgress == 0);
}

int main() {
    testChangingFlag();
    testLaunchAfterDwell();
    testLaunchOncePerHoldAndCooldown();
    testLaunchAbortedByEarlyRelease();
    testLaunchFreezesCursorAndNeedsHand();
    testLaunchDisabledPosesStayIdle();
    testPoseDebounce();
    testNaturalHandsAreNotPoses();
    testUnusedPoseIsIgnored();
    testLostHandDropsPose();
    testScrollDirectionAndMagnitude();
    testScrollInvertAndDeadzone();
    testScrollOnlyInScrollPose();
    testSwipeLeftRightOnce();
    testSwipeUpDownAndHorns();
    testReturnStrokeBlockedByCooldown();
    testSecondSwipeAfterCooldown();
    testSlowOrDiagonalOrShortIsNotASwipe();
    testNoSwipeWhileNotInBoundPose();
    testPoseChangeMidMotionDoesNotCarryHistory();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
