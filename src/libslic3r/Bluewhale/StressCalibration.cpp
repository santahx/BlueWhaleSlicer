#include "StressCalibration.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace Slic3r { namespace Bluewhale {

namespace {

// Scatter that has to be expected of the difference between two strips: the steps, misreading by one of them, the strips
constexpr double LIFT_ERROR    = 0.32;   // mm
// Error of the calculated difference for plastics to which the model was not fitted, share
constexpr double MATERIAL_ERROR = 0.3;
constexpr double NO_INFORMATION = 10.;
constexpr double MAX_EFFECT    = 4.;
constexpr double ASSUMED_ERROR = 0.5;    // of the calculated effects
// Between the first and the last strip, mm: three fine steps, which chance gives in 1 of 100 prints, and one
constexpr double WORKS         = 3. * STRESS_STEP - 1e-6;
constexpr double NO_EFFECT     = STRESS_STEP + 1e-6;

// The lift lies anywhere between the step that fits and the next one; below the first step, anywhere down to the plate.
double lift_of_step(int step)
{
    return step >= STRESS_STEPS ? STRESS_STAIR : 0.5 * ((step > 0 ? stress_step_height(step) : 0.) + stress_step_height(step + 1));
}

} // namespace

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
    auto         height     = [&r](int strip) { return stress_step_height(r.step[strip]); };
    const double measured   = height(0) - height(STRESS_STRIPS - 1);
    const double calculated = lift.front() - lift.back();
    const bool   off_stair  = r.step.front() == STRESS_STEPS;
    out.coarse  = off_stair || calculated < WORKS;
    out.verdict = measured >= WORKS ? StressVerdict::Works : measured <= NO_EFFECT && r.step.back() < STRESS_STEPS ? StressVerdict::NoEffect : StressVerdict::Unclear;
    if (calculated < STRESS_STEP || r.step.back() == STRESS_STEPS) {
        // All strips bend beyond the stair: no measure of the effect.
        out.tension.error = NO_INFORMATION;
    } else {
        auto middle_of = [&r](int strip) { return lift_of_step(r.step[strip]); };
        const double difference = middle_of(0) - middle_of(STRESS_STRIPS - 1);
        out.tension.effect = std::clamp(difference / calculated, 0., MAX_EFFECT);
        out.tension.error  = LIFT_ERROR / calculated * (off_stair ? 2. : 1.);
        if (!material.fitted)
            out.tension.error = std::hypot(out.tension.error, MATERIAL_ERROR);
        const double expected = middle_of(0) - difference * (lift[0] - lift[1]) / calculated;
        out.uneven            = !off_stair && std::abs(middle_of(1) - expected) > 3. * STRESS_STEP;
    }
    out.valid = out.tension.valid = true;
    return out;
}

double weighted_effect(const StressEffect &effect)
{
    const double measured = 1. / std::max(1e-6, effect.error * effect.error), assumed = 1. / (ASSUMED_ERROR * ASSUMED_ERROR);
    return (effect.effect * measured + assumed) / (measured + assumed);
}

StressRounds evaluate_stress_rounds(const StressNumbers &numbers, double room, const StressMaterial &material)
{
    StressRounds out;
    for (int i = 0; i < STRESS_ROUNDS; ++i) {
        StressReadings readings;
        readings.room = room;
        std::transform(numbers[i].begin(), numbers[i].end(), readings.step.begin(), stress_step_of_number);
        out.round[i] = evaluate_stress(readings, material);
        if (!out.round[i].valid)
            continue;
        if (const double effect = weighted_effect(out.round[i].tension); !out.valid() || effect < out.effect) {
            out.used   = i;
            out.effect = effect;
        }
    }
    return out;
}

}} // namespace Slic3r::Bluewhale
