#include "StressCalibration.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace Slic3r { namespace Bluewhale {

namespace {

// Calculated behaviour of the test part, see bluewhale/modell/gabel_rechnung.py. It cools differently from a large part,
// so the readings are compared with these values and not with the stress formula.
// Lift of the free end in mm for 100, 50 and 0 % fan, room 24 deg C, and ln(lift) per deg C of room temperature
constexpr std::array<double, STRESS_STRIPS> LIFT{3.64, 2.65, 0.72};
constexpr double LIFT_ROOM     = -0.028;
// Scatter that has to be expected of the difference between two strips: the steps, misreading by one of them, the strips
constexpr double LIFT_ERROR    = 0.47;   // mm
constexpr double MAX_EFFECT    = 4.;
constexpr double ASSUMED_ERROR = 0.5;    // of the calculated effects
constexpr int    WORKS         = 3;      // steps between the first and the last strip; chance gives that in 1 of 500 prints
constexpr int    NO_EFFECT     = 1;

} // namespace

int stress_strip(double y)
{
    return std::clamp(int(std::lround((y - STRESS_STRIP_FIRST) / STRESS_STRIP_PITCH)), 0, STRESS_STRIPS - 1);
}

double stress_strip_fan(int strip, double first, double last) { return first + (last - first) * strip / (STRESS_STRIPS - 1); }

StressResult evaluate_stress(const StressReadings &r)
{
    StressResult out;
    if (std::any_of(r.step.begin(), r.step.end(), [](int step) { return step < 0 || step > STRESS_STEPS; }))
        return out;

    const int    steps      = r.step.front() - r.step.back();
    const double calculated = (LIFT.front() - LIFT.back()) * std::exp(LIFT_ROOM * (std::clamp(r.room, 10., 40.) - 24.));
    out.tension.effect = std::clamp(steps * STRESS_STEP / calculated, 0., MAX_EFFECT);
    out.tension.error  = LIFT_ERROR / calculated;
    out.verdict        = steps >= WORKS ? StressVerdict::Works : steps <= NO_EFFECT ? StressVerdict::NoEffect : StressVerdict::Unclear;
    const double middle = r.step.front() - steps * (LIFT[0] - LIFT[1]) / (LIFT[0] - LIFT[2]);
    out.uneven          = std::abs(r.step[1] - middle) > 1.5;
    out.valid = out.tension.valid = true;
    return out;
}

double weighted_effect(const StressEffect &effect)
{
    const double measured = 1. / std::max(1e-6, effect.error * effect.error), assumed = 1. / (ASSUMED_ERROR * ASSUMED_ERROR);
    return (effect.effect * measured + assumed) / (measured + assumed);
}

}} // namespace Slic3r::Bluewhale
