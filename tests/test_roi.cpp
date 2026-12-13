// ROI geometry tests (any OS, no OpenCV). The same formulas were cross-checked against the Python
// reference used to evaluate the tracker (max difference ~5e-10 on 400 random cases).
#include <array>
#include <cmath>
#include <cstdio>

#include "vision/roi.h"

using namespace hollow::vision;

static int failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)
static bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) < eps; }

static void testRotationFrom() {
    CHECK(near(rotationFrom({100, 200}, {100, 100}), 0));  // pointing up
    CHECK(near(rotationFrom({100, 200}, {200, 100}), kPi / 4));  // up-right = clockwise tilt
    CHECK(near(rotationFrom({100, 200}, {200, 200}), kPi / 2));  // pointing right
    CHECK(near(rotationFrom({100, 200}, {0, 200}), -kPi / 2));   // pointing left
    CHECK(near(std::fabs(rotationFrom({100, 200}, {100, 300})), kPi));  // pointing down
    // for any direction the matrix must send "up" in the crop to the hand direction in the frame
    for (double deg = -170; deg <= 180; deg += 35) {
        const double a = deg * kPi / 180;
        const Vec2 s{300, 300}, e{300 + 80 * std::sin(a), 300 - 80 * std::cos(a)};  // direction at angle a from up
        Roi r{300, 300, 224, rotationFrom(s, e)};
        const auto m = roiMatrix(r, 224);
        const Vec2 top = apply(m, 112, 0), mid = apply(m, 112, 112);
        CHECK(near(top.x - mid.x, 112 * std::sin(a), 1e-6) && near(top.y - mid.y, -112 * std::cos(a), 1e-6));
    }
}

static void testMatrix() {
    const Roi r{400, 300, 280, 0.6};
    const auto m = roiMatrix(r, 224);
    const Vec2 c = apply(m, 112, 112);
    CHECK(near(c.x, 400) && near(c.y, 300));  // crop centre = ROI centre
    const Vec2 right = apply(m, 224, 112);    // right-middle of the crop is half a side from the centre
    CHECK(near(std::hypot(right.x - 400, right.y - 300), 140));
    // the crop spans exactly `size` frame pixels edge to edge
    const Vec2 a = apply(m, 0, 0), b = apply(m, 224, 0);
    CHECK(near(std::hypot(b.x - a.x, b.y - a.y), 280));
}

static void testRoiFromPalm() {
    // upright palm box 100x100 centred at (300,300): ROI moves up half a box, side = 3 x 100
    const Roi r = roiFromPalm({250, 250, 350, 350}, {300, 380}, {300, 300});
    CHECK(near(r.rot, 0) && near(r.cx, 300) && near(r.cy, 250) && near(r.size, 300));
    // tall box: size follows the long side, shift follows the height
    const Roi t = roiFromPalm({280, 200, 320, 300}, {300, 330}, {300, 230});
    CHECK(near(t.size, 300) && near(t.cy, 250 - 50));
    // rotated 90 degrees (hand points right): "toward the fingers" is +x
    const Roi q = roiFromPalm({250, 250, 350, 350}, {200, 300}, {300, 300});
    CHECK(near(q.rot, kPi / 2) && near(q.cx, 350) && near(q.cy, 300));
}

// Synthetic upright hand: wrist at the origin of a 100x100-ish layout.
static std::array<Vec2, 21> makeHand() {
    std::array<Vec2, 21> L{};
    for (int i = 0; i < 21; ++i) L[i] = {300.0 + 8.0 * (i % 5), 400.0 - 12.0 * (i / 5) * 3};
    L[0] = {300, 400};   // wrist
    L[9] = {300, 320};   // middle knuckle straight above the wrist
    return L;
}

static void testRoiFromLandmarksIsRotationInvariant() {
    const auto L = makeHand();
    const Roi base = roiFromLandmarks(L);
    CHECK(near(base.rot, 0));
    for (double deg : {30.0, 90.0, 150.0, -60.0}) {
        const double a = deg * kPi / 180, c = std::cos(a), s = std::sin(a);
        std::array<Vec2, 21> R;
        const Vec2 pivot{320, 380};
        for (int i = 0; i < 21; ++i) {  // rotate clockwise by a about the pivot (image coordinates)
            const double dx = L[i].x - pivot.x, dy = L[i].y - pivot.y;
            R[i] = {pivot.x + dx * c - dy * s, pivot.y + dx * s + dy * c};
        }
        const Roi r = roiFromLandmarks(R);
        const double dx = base.cx - pivot.x, dy = base.cy - pivot.y;
        CHECK(near(r.size, base.size, 1e-6));
        CHECK(near(r.cx, pivot.x + dx * c - dy * s, 1e-6) && near(r.cy, pivot.y + dx * s + dy * c, 1e-6));
        CHECK(near(std::remainder(r.rot - (base.rot + a), 2 * kPi), 0, 1e-9));
    }
}

static void testRoiFromLandmarksCoversTheHand() {
    const auto L = makeHand();
    const Roi r = roiFromLandmarks(L);
    const auto m = roiMatrix(r, 224);
    // every landmark must fall inside the crop with margin (ROI is 2x the hand extent)
    const double det = m[0] * m[4] - m[1] * m[3];
    for (const auto& p : L) {
        const double u = (m[4] * (p.x - m[2]) - m[1] * (p.y - m[5])) / det;
        const double v = (-m[3] * (p.x - m[2]) + m[0] * (p.y - m[5])) / det;
        CHECK(u > 20 && u < 204 && v > 20 && v < 204);
    }
}

static void testValid() {
    CHECK(valid({100, 100, 200, 0}, 640, 480));
    CHECK(!valid({100, 100, 5, 0}, 640, 480));       // too small
    CHECK(!valid({100, 100, 9000, 0}, 640, 480));    // absurdly large
    CHECK(!valid({NAN, 100, 200, 0}, 640, 480));
    CHECK(valid({-50, 100, 200, 0}, 640, 480));      // centre outside the frame is allowed (hand leaving view)
}

static std::array<Vec2, 21> handOfPalm(double palm) {
    std::array<Vec2, 21> h{};
    for (auto& p : h) p = {100, 100};
    h[9] = {100, 100 - palm};
    return h;
}

static void testPlausibleStep() {
    const auto base = handOfPalm(80);
    CHECK(plausibleStep(base, handOfPalm(80)));
    CHECK(plausibleStep(base, handOfPalm(100)) && plausibleStep(base, handOfPalm(60)));  // normal reach in/out
    CHECK(plausibleStep(base, handOfPalm(40)) && plausibleStep(base, handOfPalm(160)));  // limits are inclusive
    CHECK(!plausibleStep(base, handOfPalm(30)) && !plausibleStep(base, handOfPalm(200)));
    CHECK(!plausibleStep(base, handOfPalm(0)) && !plausibleStep(handOfPalm(0), base));
    auto bad = base;
    bad[9].x = NAN;
    CHECK(!plausibleStep(base, bad));
}

int main() {
    testPlausibleStep();
    testRotationFrom();
    testMatrix();
    testRoiFromPalm();
    testRoiFromLandmarksIsRotationInvariant();
    testRoiFromLandmarksCoversTheHand();
    testValid();
    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
