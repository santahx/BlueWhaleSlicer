#include "StressCalibration.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace Slic3r { namespace Bluewhale {

namespace {

// Calculated behaviour of the test part, see bluewhale/modell/stress_reference.py. It cools differently from a large part,
// so the readings are compared with these values and not with the stress formula.
// Lift in mm for 0, 10, ... 100 % fan, room 24 deg C, and ln(lift) per deg C of room temperature
constexpr std::array<double, 11> LIFT{0.70, 1.13, 1.43, 1.66, 1.86, 2.03, 2.19, 2.32, 2.44, 2.55, 2.65};
constexpr double LIFT_ROOM     = -0.029;
constexpr double GAP           = 1.2;    // mm between the tongues
constexpr double SPREAD        = 0.76;   // mm the wedge opens the gap at 30 % fan, nozzle 235 deg C
constexpr double SPREAD_FAN    = -0.23;  // ln(spread) per fan^0.7
constexpr double SPREAD_NOZZLE = 0.0026; // ln(spread) per deg C
// Scatter that has to be expected; three values are too few to tell it from themselves
constexpr double LIFT_ERROR    = 0.1;    // mm
constexpr double SPREAD_ERROR  = 0.12;   // of ln(spread)
constexpr double MAX_EFFECT    = 4.;
constexpr double ASSUMED_ERROR = 0.5;    // of the calculated effects

double fan_term(double percent) { return std::pow(std::clamp(percent / 100., 0., 1.), 0.7); }

double calculated_lift(double percent, double room)
{
    const double step = std::clamp(percent / 10., 0., double(LIFT.size() - 1));
    const size_t i    = std::min(size_t(step), LIFT.size() - 2);
    return (LIFT[i] + (step - double(i)) * (LIFT[i + 1] - LIFT[i])) * std::exp(LIFT_ROOM * (std::clamp(room, 10., 40.) - 24.));
}

} // namespace

int stress_strip(double y)
{
    return std::clamp(int(std::lround((y - STRESS_STRIP_FIRST) / STRESS_STRIP_PITCH)), 0, STRESS_STRIPS - 1);
}

double stress_strip_fan(int strip, double first, double last) { return first + (last - first) * strip / (STRESS_STRIPS - 1); }

StressResult evaluate_stress(const StressReadings &r)
{
    StressResult out;

    // Lines through the measured and the calculated lifts over the fan term
    double mean_x = 0., mean_lift = 0., mean_calculated = 0.;
    std::array<double, STRESS_STRIPS> x, calculated;
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        if (r.lift[i] <= 0.)
            return out;
        const double fan = stress_strip_fan(i, r.fan_first, r.fan_last);
        x[i]             = fan_term(fan) - fan_term(30.);
        calculated[i]    = calculated_lift(fan, r.room);
        mean_calculated += calculated[i] / STRESS_STRIPS;
        mean_x += x[i] / STRESS_STRIPS;
        mean_lift += r.lift[i] / STRESS_STRIPS;
    }
    double sxx = 0., sxy = 0., sxc = 0.;
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        sxx += (x[i] - mean_x) * (x[i] - mean_x);
        sxy += (x[i] - mean_x) * r.lift[i];
        sxc += (x[i] - mean_x) * calculated[i];
    }
    if (sxx < 1e-6)
        return out;
    const double slope = sxy / sxx, lift = mean_lift - slope * mean_x; // lift at 30 % fan
    const double calculated_slope = sxc / sxx, calculated_level = mean_calculated - calculated_slope * mean_x;
    if (lift <= 0.)
        return out;
    // The calculated lifts do not lie on a line either; that is no scatter.
    double rest = 0.;
    for (int i = 0; i < STRESS_STRIPS; ++i)
        rest += std::pow(r.lift[i] - lift - slope * x[i] - (calculated[i] - calculated_level - calculated_slope * x[i]) * lift / calculated_level, 2);
    const double scatter    = std::max(LIFT_ERROR, std::sqrt(rest / (STRESS_STRIPS - 2)));
    const double lift_error = scatter * std::sqrt(1. / STRESS_STRIPS + mean_x * mean_x / sxx);

    // Mean spread, each freed from the calculated influence of fan and nozzle
    std::array<double, STRESS_STRIPS> spread{};
    int    count = 0;
    double mean_spread = 0.;
    for (int i = 0; i < STRESS_STRIPS; ++i)
        if (r.split[i] > GAP + 0.05) {
            spread[count] = std::log((r.split[i] - GAP) / SPREAD) - SPREAD_FAN * x[i] - SPREAD_NOZZLE * (r.nozzle - 235.);
            mean_spread += spread[count++];
        }
    if (count == 0)
        return out;
    mean_spread /= count;
    double spread_rest = 0.;
    for (int i = 0; i < count; ++i)
        spread_rest += std::pow(spread[i] - mean_spread, 2);
    const double spread_error = std::max(SPREAD_ERROR, count > 1 ? std::sqrt(spread_rest / (count - 1)) : 0.) / std::sqrt(double(count));

    out.tension.effect = std::clamp(slope / lift * calculated_level / calculated_slope, 0., MAX_EFFECT);
    out.tension.error  = scatter / std::sqrt(sxx) / lift * calculated_level / calculated_slope;
    // Risk = tension / bond
    const double risk  = lift / calculated_level / std::exp(mean_spread);
    out.risk.effect    = std::clamp(risk, 0., MAX_EFFECT);
    out.risk.error     = risk * std::hypot(lift_error / lift, spread_error);
    out.valid = out.tension.valid = out.risk.valid = std::isfinite(out.tension.error) && std::isfinite(out.risk.error);
    return out;
}

double weighted_effect(const StressEffect &effect)
{
    const double measured = 1. / std::max(1e-6, effect.error * effect.error), assumed = 1. / (ASSUMED_ERROR * ASSUMED_ERROR);
    return (effect.effect * measured + assumed) / (measured + assumed);
}

}} // namespace Slic3r::Bluewhale
