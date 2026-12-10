// Platform-independent tests for the cursor mapping + smoothing (no OpenCV, no Win32).
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "gesture/cursor_mapper.h"

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

using hollow::gesture::CursorMapper;
using hollow::gesture::OneEuro;

static void testRegionMapping() {
    CursorMapper m;
    const int W = 1920, H = 1080;
    auto c = m.map(0.5f, 0.5f, 1.0 / 60, W, H);
    CHECK(std::abs(c.first - (W - 1) / 2) <= 1);
    CHECK(std::abs(c.second - (H - 1) / 2) <= 1);

    CursorMapper corner;  // outside the active region clamps to the screen edge
    auto tl = corner.map(0.0f, 0.0f, 1.0 / 60, W, H);
    CHECK(tl.first == 0 && tl.second == 0);
    CursorMapper corner2;
    auto br = corner2.map(1.0f, 1.0f, 1.0 / 60, W, H);
    CHECK(br.first == W - 1 && br.second == H - 1);
}

static void testFirstSamplePassesThrough() {
    OneEuro f;
    CHECK(std::abs(f.filter(123.0, 1.0 / 60) - 123.0) < 1e-9);
}

static void testJitterIsReduced() {
    OneEuro f(1.0, 0.02);
    double inVar = 0, outVar = 0;
    const int N = 600;
    for (int i = 0; i < N; ++i) {
        const double noise = ((i * 7919) % 11 - 5) * 0.5;  // deterministic +-2.5 px jitter
        const double out = f.filter(500.0 + noise, 1.0 / 60);
        if (i > 60) { inVar += noise * noise; outVar += (out - 500.0) * (out - 500.0); }
    }
    CHECK(outVar < inVar * 0.5);
}

static void testFastMotionTracks() {
    OneEuro f(1.0, 0.02);
    f.filter(0.0, 1.0 / 60);
    double out = 0;
    for (int i = 0; i < 30; ++i) out = f.filter(1000.0, 1.0 / 60);  // 0.5 s step
    CHECK(out > 900.0);
}

static void testResetForgetsHistory() {
    CursorMapper m;
    m.map(0.1f, 0.1f, 1.0 / 60, 1000, 1000);
    m.reset();
    auto p = m.map(0.9f, 0.9f, 1.0 / 60, 1000, 1000);
    CHECK(p.first == 999 && p.second == 999);  // no smoothing from the old position
}

int main() {
    testRegionMapping();
    testFirstSamplePassesThrough();
    testJitterIsReduced();
    testFastMotionTracks();
    testResetForgetsHistory();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
