#pragma once

#include <array>

namespace Slic3r { namespace Bluewhale {

// Geometry of resources/calib/stress_balance/stress_short.stl (bluewhale/modell/stress_short.py): three strips side by side in
// Y, each with a pair of tongues at its end. The measuring wedge (stress_wedge.stl) lies behind them as an object of its own.
// The stress formula acts on the first strip not at all, on the second with half and on the third with full strength. In a part
// this small only its fan speed can differ.
constexpr int    STRESS_STRIPS      = 3;
constexpr double STRESS_STRIP_PITCH = 12.;  // mm, in Y
constexpr double STRESS_STRIP_FIRST = 4.5;  // mm from the front edge of the part to the middle of the first strip
constexpr double STRESS_LEG_Z       = 0.4;  // mm, the legs start here
constexpr double STRESS_DECK_Z      = 7.12; // mm, the strips start here
constexpr double STRESS_LEG_LAYER   = 0.28; // mm, 24 layers; only saves time
constexpr double STRESS_DECK_SPEED  = 50.;  // mm/s; the calculated lift holds for this speed

// Strip at a distance from the front edge of the part
int    stress_strip(double y);
// Fan speed of a strip, in the unit of first and last
double stress_strip_fan(int strip, double first, double last);

struct StressEffect
{
    bool   valid  = false;
    double effect = 1.; // measured / calculated
    double error  = 0.; // standard error of effect
};

// What was printed and read. Fan in percent, without the formula and with its full strength, temperatures in deg C, lengths in mm; 0 = not measured.
struct StressReadings
{
    double fan_first = 100., fan_last = 0.;
    double nozzle = 235., room = 24.;
    std::array<double, STRESS_STRIPS> lift{};  // of the free end of the strip
    std::array<double, STRESS_STRIPS> split{}; // thickness of the wedge when a tongue cracked
};

struct StressResult
{
    bool         valid = false;
    StressEffect tension; // how strongly the formula lowers the tension
    StressEffect risk;    // crack risk the formula starts from
};
// Needs the lift of all strips and at least one split.
StressResult evaluate_stress(const StressReadings &readings);

// Mean of the measured value and the calculated one (1), weighted by their errors: a measurement that scatters a lot
// changes the formula only a little.
double weighted_effect(const StressEffect &effect);

}} // namespace Slic3r::Bluewhale
