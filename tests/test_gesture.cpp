// Platform-independent tests for pinch/click logic, fist detection and debouncing.
#include <cstdio>
#include <vector>

#include "gesture/hand_features.h"
#include "gesture/pinch.h"

using namespace hollow;
using namespace hollow::gesture;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

static constexpr double DT = 1.0 / 30;
static constexpr double OPEN = 1.0;  // a ratio far above any threshold

// Hand with wrist (0.5,0.9) and knuckles at y=0.6 (palm length 0.3). Fingers extended or curled.
static Hand makeHand(bool fist) {
    Hand h;
    for (auto& l : h) l = {0.5f, 0.5f, 0.f};
    h[lm::Wrist] = {0.5f, 0.9f, 0};
    const int mcp[] = {lm::IndexMcp, lm::MiddleMcp, lm::RingMcp, lm::PinkyMcp};
    const int tip[] = {lm::IndexTip, lm::MiddleTip, lm::RingTip, lm::PinkyTip};
    for (int i = 0; i < 4; ++i) {
        const float x = 0.4f + 0.1f * i;
        h[mcp[i]] = {x, 0.6f, 0};
        h[tip[i]] = {x, fist ? 0.68f : 0.3f, 0};  // curled tip ~0.22 from wrist vs knuckle 0.3
    }
    h[lm::ThumbTip] = {0.3f, 0.5f, 0};
    return h;
}

static int count(const std::vector<ClickEvent>& ev, Button b, bool down) {
    int n = 0;
    for (const auto& e : ev) n += (e.button == b && e.down == down);
    return n;
}

static void testFeatures() {
    Hand open = makeHand(false), fist = makeHand(true);
    CHECK(!isFist(open, 1.0));
    CHECK(isFist(fist, 1.0));
    CHECK(std::abs(palmSize(open, 1.0) - 0.3) < 1e-6);

    // thumb 0.03 from index tip -> ratio 0.1; aspect scales the x distance only
    open[lm::IndexTip] = {0.33f, 0.5f, 0};
    open[lm::ThumbTip] = {0.30f, 0.5f, 0};
    CHECK(std::abs(pinchRatio(open, lm::IndexTip, 1.0) - 0.1) < 1e-4);
    // aspect 2: dx doubles (0.06) but palm length is vertical (0.3) -> ratio 0.2
    CHECK(std::abs(pinchRatio(open, lm::IndexTip, 2.0) - 0.2) < 1e-4);
}

static void testDebounce() {
    Debounce d(3, 3);
    CHECK(!d.update(true));
    CHECK(!d.update(true));
    CHECK(d.update(true));    // third frame flips on
    CHECK(d.update(false));
    CHECK(d.update(true));    // blip resets the off counter
    CHECK(d.update(false));
    CHECK(d.update(false));
    CHECK(!d.update(false));  // three in a row flips off
}

static void testLeftPressDragRelease() {
    ClickController c;
    CHECK(c.update(true, 0.1, OPEN, false, DT).empty());  // frame 1: debounce
    auto ev = c.update(true, 0.1, OPEN, false, DT);       // frame 2: press
    CHECK(count(ev, Button::Left, true) == 1 && c.leftDown());
    // hysteresis: between down (0.28) and up (0.42) stays pressed
    for (int i = 0; i < 10; ++i) CHECK(c.update(true, 0.35, OPEN, false, DT).empty());
    CHECK(c.leftDown());
    CHECK(c.update(true, 0.6, OPEN, false, DT).empty());  // 1st frame above up
    ev = c.update(true, 0.6, OPEN, false, DT);
    CHECK(count(ev, Button::Left, false) == 1 && !c.leftDown());
}

static void testSingleFrameBlipIgnored() {
    ClickController c;
    c.update(true, 0.1, OPEN, false, DT);
    c.update(true, OPEN, OPEN, false, DT);
    auto ev = c.update(true, 0.1, OPEN, false, DT);
    CHECK(ev.empty() && !c.leftDown());
}

static void testRightClickAndExclusivity() {
    ClickController c;
    c.update(true, OPEN, 0.1, false, DT);
    auto ev = c.update(true, OPEN, 0.1, false, DT);
    CHECK(count(ev, Button::Right, true) == 1 && c.rightDown());
    // while right is held, an index pinch must not press left
    for (int i = 0; i < 5; ++i) c.update(true, 0.1, 0.1, false, DT);
    CHECK(!c.leftDown());

    ClickController both;  // both below threshold from the start: tighter pinch (index) wins
    both.update(true, 0.1, 0.2, false, DT);
    ev = both.update(true, 0.1, 0.2, false, DT);
    CHECK(count(ev, Button::Left, true) == 1 && !both.rightDown());
}

static void testClutchSuppressesPressButNotRelease() {
    ClickController c;
    for (int i = 0; i < 5; ++i) CHECK(c.update(true, 0.1, OPEN, true, DT).empty());  // clutched: no press
    CHECK(!c.leftDown());

    ClickController d;
    d.update(true, 0.1, OPEN, false, DT);
    d.update(true, 0.1, OPEN, false, DT);
    CHECK(d.leftDown());
    d.update(true, 0.8, OPEN, true, DT);
    auto ev = d.update(true, 0.8, OPEN, true, DT);  // clutch does not trap a held button
    CHECK(count(ev, Button::Left, false) == 1);
}

static void testLostHandReleases() {
    ClickController c;
    c.update(true, 0.1, OPEN, false, DT);
    c.update(true, 0.1, OPEN, false, DT);
    CHECK(c.leftDown());
    for (int i = 0; i < 5; ++i) CHECK(c.update(false, 1e9, 1e9, false, DT).empty());  // 5/30 s < 0.25 s grace
    CHECK(c.leftDown());
    std::vector<ClickEvent> ev;
    for (int i = 0; i < 5; ++i) {
        auto e = c.update(false, 1e9, 1e9, false, DT);
        ev.insert(ev.end(), e.begin(), e.end());
    }
    CHECK(count(ev, Button::Left, false) == 1 && !c.leftDown());
}

static void testHandReturnsWithinGraceKeepsDrag() {
    ClickController c;
    c.update(true, 0.1, OPEN, false, DT);
    c.update(true, 0.1, OPEN, false, DT);
    for (int i = 0; i < 3; ++i) c.update(false, 1e9, 1e9, false, DT);
    c.update(true, 0.1, OPEN, false, DT);
    CHECK(c.leftDown());
}

static void testReleaseAll() {
    ClickController c;
    c.update(true, 0.1, OPEN, false, DT);
    c.update(true, 0.1, OPEN, false, DT);
    auto ev = c.releaseAll();
    CHECK(count(ev, Button::Left, false) == 1 && !c.leftDown());
    CHECK(c.releaseAll().empty());
}

int main() {
    testFeatures();
    testDebounce();
    testLeftPressDragRelease();
    testSingleFrameBlipIgnored();
    testRightClickAndExclusivity();
    testClutchSuppressesPressButNotRelease();
    testLostHandReleases();
    testHandReturnsWithinGraceKeepsDrag();
    testReleaseAll();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
