#include "StressCalibration.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace Slic3r { namespace Bluewhale {

namespace {

// Scatter that has to be expected of the difference between two strips: the steps, misreading by one of them, the strips
constexpr double LIFT_ERROR    = 0.47;   // mm
// Error of the calculated difference for plastics to which the model was not fitted, share
constexpr double MATERIAL_ERROR = 0.3;
constexpr double NO_INFORMATION = 10.;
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

StressResult evaluate_stress(const StressReadings &r, const StressMaterial &material)
{
    StressResult out;
    if (std::any_of(r.step.begin(), r.step.end(), [](int step) { return step < 0 || step > STRESS_STEPS; }))
        return out;

    // The part cools differently from a large one, so the readings are compared with its calculated lift
    // (bluewhale/modell/gabel_rechnung.py) and not with the stress formula. The stair ends at its highest step.
    std::array<double, STRESS_STRIPS> lift = material.lift;
    for (double &l : lift)
        l = std::min(STRESS_STAIR, l * std::exp(material.lift_room * (std::clamp(r.room, 10., 40.) - 24.)));
    const int    steps      = r.step.front() - r.step.back();
    const double calculated = lift.front() - lift.back();
    const bool   off_stair  = r.step.front() == STRESS_STEPS;
    out.coarse  = off_stair || calculated < WORKS * STRESS_STEP;
    out.verdict = steps >= WORKS ? StressVerdict::Works : steps <= NO_EFFECT && r.step.back() < STRESS_STEPS ? StressVerdict::NoEffect : StressVerdict::Unclear;
    if (calculated < STRESS_STEP || r.step.back() == STRESS_STEPS) {
        // All strips bend beyond the stair: no measure of the effect.
        out.tension.error = NO_INFORMATION;
    } else {
        out.tension.effect = std::clamp(steps * STRESS_STEP / calculated, 0., MAX_EFFECT);
        out.tension.error  = LIFT_ERROR / calculated * (off_stair ? 2. : 1.);
        if (!material.fitted)
            out.tension.error = std::hypot(out.tension.error, MATERIAL_ERROR);
        const double middle = r.step.front() - steps * (lift[0] - lift[1]) / calculated;
        out.uneven          = !off_stair && std::abs(r.step[1] - middle) > 1.5;
    }
    out.valid = out.tension.valid = true;
    return out;
}

double weighted_effect(const StressEffect &effect)
{
    const double measured = 1. / std::max(1e-6, effect.error * effect.error), assumed = 1. / (ASSUMED_ERROR * ASSUMED_ERROR);
    return (effect.effect * measured + assumed) / (measured + assumed);
}

}} // namespace Slic3r::Bluewhale
