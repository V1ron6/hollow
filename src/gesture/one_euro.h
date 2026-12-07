#pragma once
#include <cmath>

namespace hollow::gesture {

// One-Euro filter (Casiez et al., 2012): low lag when moving fast, low jitter when slow.
class OneEuro {
public:
    OneEuro(double minCutoff = 1.0, double beta = 0.02, double dCutoff = 1.0)
        : minCutoff_(minCutoff), beta_(beta), dCutoff_(dCutoff) {}

    // dt in seconds between samples.
    double filter(double x, double dt) {
        if (!init_) { init_ = true; xPrev_ = x; dxPrev_ = 0; return x; }
        const double dx = (x - xPrev_) / dt;
        const double dxHat = lerp(dxPrev_, dx, alpha(dCutoff_, dt));
        const double cutoff = minCutoff_ + beta_ * std::fabs(dxHat);
        const double xHat = lerp(xPrev_, x, alpha(cutoff, dt));
        xPrev_ = xHat; dxPrev_ = dxHat;
        return xHat;
    }

    void reset() { init_ = false; }

private:
    static double alpha(double cutoff, double dt) {
        const double tau = 1.0 / (2.0 * 3.14159265358979 * cutoff);
        return 1.0 / (1.0 + tau / dt);
    }
    static double lerp(double a, double b, double t) { return a + (b - a) * t; }

    double minCutoff_, beta_, dCutoff_;
    double xPrev_ = 0, dxPrev_ = 0;
    bool init_ = false;
};

}  // namespace hollow::gesture
