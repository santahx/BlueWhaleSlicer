#pragma once

#include "StressMaterial.hpp"

#include <array>

namespace Slic3r { namespace Bluewhale {

// Geometry of resources/calib/stress_balance/gabel.stl (bluewhale/modell/gabel.py): three strips side by side in Y that hang on
// one grip. The stress formula acts on the first strip not at all, on the second with half and on the third with full strength.
// In a part this small only its fan speed can differ.
constexpr int    STRESS_STRIPS      = 3;
constexpr double STRESS_STRIP_PITCH = 12.;  // mm, in Y
constexpr double STRESS_STRIP_FIRST = 8.5;  // mm from the front edge of the part to the middle of the first strip
constexpr double STRESS_LEG_Z       = 0.4;  // mm, the legs start here
constexpr double STRESS_DECK_Z      = 7.12; // mm, the strips start here
constexpr double STRESS_LEG_LAYER   = 0.28; // mm, 24 layers; only saves time
constexpr double STRESS_DECK_SPEED  = 50.;  // mm/s; the calculated lift holds for this speed
// Fan speed in percent without the formula and with its full strength. Always the whole range: with the fan speed of a usual
// PETG preset the strips would differ by less than three steps of the stair.
constexpr double STRESS_FAN_FIRST   = 100.;
constexpr double STRESS_FAN_LAST    = 0.;
constexpr int    STRESS_STEPS       = 14;   // of the measuring stair (treppe.stl); PETG needs about five of them
constexpr double STRESS_STEP        = 0.56; // mm from one step to the next
constexpr double STRESS_STAIR       = STRESS_STEPS * STRESS_STEP; // mm, what bends more than this cannot be told apart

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

// The number of the highest step of the stair that fits under the free end of each strip; 0 = none fits, -1 = not read
struct StressReadings
{
    std::array<int, STRESS_STRIPS> step{-1, -1, -1};
    double                         room = 24.; // deg C
};

enum class StressVerdict { Works, Unclear, NoEffect };

struct StressResult
{
    bool          valid = false;
    StressEffect  tension; // how strongly the formula lowers the tension
    StressVerdict verdict = StressVerdict::Unclear;
    bool          uneven  = false; // the middle strip does not fit to the other two: probably misread
    bool          coarse  = false; // the strips bend too little or too much for the stair, so the result counts less
};
// Needs the steps of all strips.
StressResult evaluate_stress(const StressReadings &readings, const StressMaterial &material);

// Mean of the measured value and the calculated one (1), weighted by their errors: a measurement that scatters a lot
// changes the formula only a little.
double weighted_effect(const StressEffect &effect);

}} // namespace Slic3r::Bluewhale
