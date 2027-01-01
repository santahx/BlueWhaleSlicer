#include "StressCalibration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Slic3r { namespace Bluewhale {

int stress_test_segments(double start, double end, double step)
{
    if (!(std::abs(step) > 0.))
        return 1;
    return std::clamp(int(std::floor(std::abs(end - start) / std::abs(step) + 1.001)), 1, STRESS_TEST_SEGMENTS);
}

int stress_test_segment(double z, int segments)
{
    if (segments < 1 || z < STRESS_TEST_FOOT)
        return -1;
    return std::min(segments - 1, int((z - STRESS_TEST_FOOT - 1e-4) / STRESS_TEST_SEGMENT));
}

StressTestResult evaluate_stress_test(bool nozzle, double start, double step, const std::vector<double> &grams)
{
    StressTestResult    out;
    std::vector<double> xs, ys;
    double              top = 0.;
    for (size_t i = 0; i < grams.size(); ++i)
        if (grams[i] > 0.) {
            const double value = start + double(i) * step;
            xs.push_back(nozzle ? value : std::pow(std::clamp(value / 100., 0., 1.), 0.7));
            ys.push_back(std::log(grams[i]));
            if (grams[i] > top)
                top = grams[i], out.best = value;
        }
    if (xs.size() < 2)
        return out;
    double mx = 0., my = 0., sxx = 0., sxy = 0., syy = 0.;
    for (size_t i = 0; i < xs.size(); ++i)
        mx += xs[i] / xs.size(), my += ys[i] / xs.size();
    for (size_t i = 0; i < xs.size(); ++i) {
        sxx += (xs[i] - mx) * (xs[i] - mx);
        sxy += (xs[i] - mx) * (ys[i] - my);
        syy += (ys[i] - my) * (ys[i] - my);
    }
    if (sxx <= 0.)
        return out;
    // Weld strength assumed by the formula: +0.56 % per deg C, and exp(-0.21 * fan^0.7)
    out.effect = std::clamp(sxy / sxx / (nozzle ? 0.0056 : -0.21), 0., 4.);
    out.fit    = syy > 0. ? sxy * sxy / (sxx * syy) : 1.;
    out.valid  = true;
    return out;
}

}} // namespace Slic3r::Bluewhale
