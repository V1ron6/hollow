// PointGuard (cursor teleport protection) and cursor deadband tests. Any OS.
#include <cstdio>

#include "gesture/cursor_mapper.h"
#include "gesture/point_guard.h"

using namespace hollow::gesture;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

constexpr double DT = 1.0 / 30, ASPECT = 4.0 / 3.0;

static PointGuard::Result feed(PointGuard& g, float x, float y) { return g.update(true, x, y, DT, ASPECT); }
static void lockAt(PointGuard& g, float x, float y) { for (int i = 0; i < 6; ++i) feed(g, x, y); }

static void testAcquireNeedsStillness() {
    PointGuard g;
    CHECK(!feed(g, 0.5f, 0.5f).valid);
    CHECK(!feed(g, 0.5f, 0.5f).valid);
    CHECK(!feed(g, 0.5f, 0.5f).valid);
    const auto r = feed(g, 0.5f, 0.5f);  // 4th steady frame
    CHECK(r.valid && r.relocked && r.x == 0.5f);
    // a candidate that keeps jumping around never gets control
    PointGuard h;
    for (int i = 0; i < 20; ++i) CHECK(!feed(h, i % 2 ? 0.2f : 0.8f, 0.5f).valid);
}

static void testNormalMotionPassesThrough() {
    PointGuard g;
    lockAt(g, 0.3f, 0.5f);
    float x = 0.3f;
    for (int i = 0; i < 60; ++i) {  // 1.2 frame-heights/s sweep, with jitter
        x += 0.01f;
        const auto r = feed(g, x + (i % 2 ? 0.003f : -0.003f), 0.5f);
        CHECK(r.valid && !r.relocked && std::fabs(r.x - (x + (i % 2 ? 0.003f : -0.003f))) < 1e-6);
    }
}

static void testSpikeIsHeldThenIgnored() {
    PointGuard g;
    lockAt(g, 0.3f, 0.5f);
    for (int i = 0; i < 3; ++i) {  // 3 frames at a wild position (a wrong detection)
        const auto r = feed(g, 0.9f, 0.1f);
        CHECK(r.valid && r.x == 0.3f && r.y == 0.5f && !r.relocked);  // cursor stays where it was
    }
    const auto back = feed(g, 0.31f, 0.5f);  // true hand again: no delay, no jump
    CHECK(back.valid && !back.relocked && back.x == 0.31f);
    // spikes that do not agree with each other never relock
    PointGuard h;
    lockAt(h, 0.3f, 0.5f);
    for (int i = 0; i < 20; ++i) {
        const auto r = feed(h, i % 2 ? 0.9f : 0.05f, i % 2 ? 0.9f : 0.05f);
        CHECK(r.x == 0.3f && !r.relocked);
    }
}

static void testPersistentJumpRelocks() {
    PointGuard g;
    lockAt(g, 0.3f, 0.5f);
    PointGuard::Result r;
    for (int i = 0; i < 3; ++i) { r = feed(g, 0.8f, 0.5f); CHECK(r.x == 0.3f && !r.relocked); }
    r = feed(g, 0.8f, 0.5f);  // 4th frame there: accept
    CHECK(r.valid && r.relocked && r.x == 0.8f);
    r = feed(g, 0.81f, 0.5f);
    CHECK(r.x == 0.81f && !r.relocked);
}

static void testDropouts() {
    PointGuard g;
    lockAt(g, 0.3f, 0.5f);
    for (int i = 0; i < 4; ++i) CHECK(!g.update(false, 0, 0, DT, ASPECT).valid);  // 0.13 s lost
    CHECK(g.locked());
    const auto r = feed(g, 0.33f, 0.5f);  // back close by: immediately valid, no re-acquire delay
    CHECK(r.valid && !r.relocked && r.x == 0.33f);
    for (int i = 0; i < 12; ++i) g.update(false, 0, 0, DT, ASPECT);  // 0.4 s lost: lock dropped
    CHECK(!g.locked());
    CHECK(!feed(g, 0.7f, 0.2f).valid);  // must stay put again before it controls the cursor
}

static void testDisabledAndReset() {
    PointGuard::Config c;
    c.enabled = false;
    PointGuard g(c);
    const auto r = feed(g, 0.9f, 0.1f);
    CHECK(r.valid && r.x == 0.9f && !r.relocked);
    CHECK(!g.update(false, 0, 0, DT, ASPECT).valid);
    PointGuard h;
    lockAt(h, 0.5f, 0.5f);
    h.reset();
    CHECK(!h.locked() && !feed(h, 0.5f, 0.5f).valid);
}

static void testSpeedLimitScalesWithFrameTime() {
    // the same 0.2-high jump is a plausible move after a 0.15 s hitch but not within one 30 fps frame
    PointGuard a, b;
    lockAt(a, 0.3f, 0.5f);
    lockAt(b, 0.3f, 0.5f);
    CHECK(a.update(true, 0.3f, 0.7f, DT, ASPECT).y == 0.5f);
    CHECK(b.update(true, 0.3f, 0.7f, 0.15, ASPECT).y == 0.7f);
}

static void testDeadband() {
    CursorConfig c;
    c.deadbandPx = 3;
    c.minCutoff = 1000;  // effectively no smoothing, to isolate the deadband
    c.beta = 0;
    CursorMapper m(c);
    const auto p0 = m.map(0.5f, 0.5f, DT, 1920, 1080);
    const auto p1 = m.map(0.5f + 1.0f / 1920 * 0.8f, 0.5f, DT, 1920, 1080);  // ~1 px: ignored
    CHECK(p1 == p0);
    const auto p2 = m.map(0.5f + 10.0f / 1920 * 0.8f, 0.5f, DT, 1920, 1080);  // ~10 px: follows
    CHECK(p2.first - p0.first >= 8);
    m.reset();
    const auto p3 = m.map(0.2f, 0.2f, DT, 1920, 1080);  // after reset the first sample is taken as is
    CHECK(p3.first < p0.first);
    CursorConfig d;
    d.deadbandPx = 0;
    d.minCutoff = 1000; d.beta = 0;
    CursorMapper n(d);
    const auto q0 = n.map(0.5f, 0.5f, DT, 1920, 1080);
    CHECK(n.map(0.5f + 2.0f / 1920 * 0.8f, 0.5f, DT, 1920, 1080) != q0);  // no deadband: a 2 px move follows
}

int main() {
    testAcquireNeedsStillness();
    testNormalMotionPassesThrough();
    testSpikeIsHeldThenIgnored();
    testPersistentJumpRelocks();
    testDropouts();
    testDisabledAndReset();
    testSpeedLimitScalesWithFrameTime();
    testDeadband();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
