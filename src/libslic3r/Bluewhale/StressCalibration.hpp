#pragma once

#include "StressMaterial.hpp"

#include <array>

namespace Slic3r { namespace Bluewhale {

// The test parts are three strips (resources/calib/stress_balance/streifen_1.stl to _3.stl, bluewhale/modell/gabel.py), printed
// one after the other. The whole stress formula acts on them: not at all on the first, with half its strength on the second and
// fully on the third. Each strip gets one fan speed, one nozzle and one bed temperature.
constexpr int    STRESS_STRIPS      = 3;
constexpr double STRESS_LEG_Z       = 0.4;  // mm, the legs start here
constexpr double STRESS_DECK_Z      = 7.12; // mm, the strips start here
constexpr double STRESS_LEG_LAYER   = 0.28; // mm, 24 layers; only saves time
constexpr double STRESS_DECK_SPEED  = 50.;  // mm/s; the calculated lift holds for this speed
// Fan speed in percent without the formula and with its full strength. Always the whole range: with the fan speed of a usual
// PETG preset the strips would differ by less than three steps of the stair.
constexpr double STRESS_FAN_FIRST   = 100.;
constexpr double STRESS_FAN_LAST    = 0.;
// Nozzle and bed warmer by, with the full strength of the formula: the default limits of the balance
constexpr double STRESS_NOZZLE_LAST = 8.;
constexpr double STRESS_BED_LAST    = 5.;
// Free space on the right of each strip for the lines that clean the nozzle
constexpr double STRESS_CLEAN_WIDTH = 8.;   // mm
constexpr int    STRESS_STEPS       = 14;   // of the measuring stair (treppe.stl); PETG needs about five of them
constexpr double STRESS_STEP        = 0.56; // mm from one step to the next
constexpr double STRESS_STAIR       = STRESS_STEPS * STRESS_STEP; // mm, what bends more than this cannot be told apart

// Share of the formula that acts on a strip, 0..1
inline double stress_strip_share(int strip) { return double(strip) / (STRESS_STRIPS - 1); }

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
