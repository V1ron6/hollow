// Multi-monitor geometry + calibration state machine tests (any OS).
#include <cstdio>

#include "core/desktop.h"
#include "gesture/calibration.h"

using namespace hollow;
using namespace hollow::gesture;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

static void testMonitors() {
    // primary 1920x1080 at origin, a second monitor to its LEFT (negative x) and one above
    std::vector<Rect> m;
    m.push_back({0, 0, 1920, 1080});
    m.push_back({-1280, 56, 1280, 1024});
    m.push_back({0, -1080, 1920, 1080});
    CHECK(pickMonitor(1, m).x == 0 && pickMonitor(1, m).w == 1920);
    CHECK(pickMonitor(2, m).x == -1280);
    const Rect all = pickMonitor(kMonitorAll, m);
    CHECK(all.x == -1280 && all.y == -1080 && all.w == 3200 && all.h == 2160);
    CHECK(pickMonitor(9, m).x == 0 && pickMonitor(0, m).w == 1920);  // missing monitor -> primary
    CHECK(pickMonitor(2, {}, {5, 6, 7, 8}).w == 7);                  // nothing enumerated -> fallback
}

static void testAbsoluteCoord() {
    const Rect all{-1280, -1080, 3200, 2160};
    CHECK(absoluteCoord(-1280, all.x, all.w) == 0);
    CHECK(absoluteCoord(-1280 + 3199, all.x, all.w) == 65535);
    CHECK(absoluteCoord(0, all.x, all.w) > 26000 && absoluteCoord(0, all.x, all.w) < 26500);  // 1280/3199
    CHECK(absoluteCoord(-5000, all.x, all.w) == 0 && absoluteCoord(9999, all.x, all.w) == 65535);
    CHECK(absoluteCoord(0, 0, 1) == 0);
}

static void still(Calibrator& c, float x, float y, double sec) {
    for (double t = 0; t < sec; t += 1.0 / 30) c.update(true, x, y, 1.0 / 30);
}

static void testCalibrationHappyPath() {
    Calibrator c;
    still(c, 0.2f, 0.25f, 0.5);
    CHECK(c.state() == Calibrator::State::TopLeft && c.progress() > 0.3 && c.progress() < 0.7);
    still(c, 0.2f, 0.25f, 0.7);
    CHECK(c.state() == Calibrator::State::BottomRight && c.hasFirst());
    still(c, 0.2f, 0.25f, 2.0);  // hand has not moved: must not capture the same spot again
    CHECK(c.state() == Calibrator::State::BottomRight);
    still(c, 0.8f, 0.75f, 1.2);
    CHECK(c.state() == Calibrator::State::Done);
    const auto& r = c.region();
    CHECK(std::fabs(r.x0 - 0.2f) < 1e-3 && std::fabs(r.y0 - 0.25f) < 1e-3);
    CHECK(std::fabs(r.x1 - 0.8f) < 1e-3 && std::fabs(r.y1 - 0.75f) < 1e-3);
}

static void testCalibrationNeedsStillnessAndHand() {
    Calibrator c;
    for (int i = 0; i < 90; ++i) c.update(true, 0.2f + 0.05f * (i % 2), 0.2f, 1.0 / 30);  // wandering
    CHECK(c.state() == Calibrator::State::TopLeft && c.progress() < 0.2);
    still(c, 0.2f, 0.2f, 0.6);
    c.update(false, 0, 0, 1.0 / 30);  // hand lost: progress restarts
    CHECK(c.progress() == 0);
    still(c, 0.2f, 0.2f, 0.6);
    CHECK(c.state() == Calibrator::State::TopLeft);
}

static void testCalibrationRejectsBadRegion() {
    Calibrator c;
    still(c, 0.5f, 0.5f, 1.2);
    still(c, 0.2f, 0.7f, 1.2);  // bottom-right is left of top-left
    CHECK(c.state() == Calibrator::State::Failed && !c.error().empty());
    Calibrator d;
    still(d, 0.2f, 0.2f, 1.2);
    still(d, 0.45f, 0.5f, 1.2);  // 25% wide, 30% tall: accepted
    CHECK(d.state() == Calibrator::State::Done);
    Calibrator e;
    still(e, 0.2f, 0.2f, 1.2);
    still(e, 0.33f, 0.45f, 1.2);  // only 13% wide: rejected
    CHECK(e.state() == Calibrator::State::Failed);
}

int main() {
    testMonitors();
    testAbsoluteCoord();
    testCalibrationHappyPath();
    testCalibrationNeedsStillnessAndHand();
    testCalibrationRejectsBadRegion();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
