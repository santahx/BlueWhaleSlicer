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
// PETG preset the strips would differ too little.
constexpr double STRESS_FAN_FIRST   = 100.;
constexpr double STRESS_FAN_LAST    = 0.;
// Nozzle and bed warmer by, with the full strength of the formula: the default limits of the balance
constexpr double STRESS_NOZZLE_LAST = 8.;
constexpr double STRESS_BED_LAST    = 5.;
// Free space on the right of each strip for the lines that clean the nozzle
constexpr double STRESS_CLEAN_WIDTH = 8.;   // mm
constexpr int    STRESS_STEPS       = 18;   // of the measuring stair (treppe.stl); PETG needs about ten of them
constexpr int    STRESS_FINE_STEPS  = 12;   // above this the steps are twice as high, for plastics that bend more
constexpr double STRESS_STEP        = STRESS_LEG_LAYER; // mm from one step to the next, one layer

// Height of a step in mm
constexpr double stress_step_height(int step) { return STRESS_LEG_Z + STRESS_STEP * (step + (step > STRESS_FINE_STEPS ? step - STRESS_FINE_STEPS : 0)); }
constexpr double STRESS_STAIR       = stress_step_height(STRESS_STEPS); // mm, what bends more than this cannot be told apart

// Share of the formula that acts on a strip, 0..1
inline double stress_strip_share(int strip) { return double(strip) / (STRESS_STRIPS - 1); }

struct StressEffect
{
    bool   valid  = false;
    double effect = 1.; // measured / calculated
    double error  = 0.; // standard error of effect
};

// The number of the highest step of the stair that fits under the free end of each strip, read once all feet are free; 0 = none fits, -1 = not read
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

// The user reads the first number in front of the foot, which hides the highest step that fits under it. 0 = not read
inline int stress_step_of_number(int number) { return number - 1; }
constexpr int STRESS_LAST_NUMBER = STRESS_STEPS + 1; // the whole stair fits under the foot

// The strips are measured twice: as soon as they are free, which shows the tension from printing, and about an hour later, when
// the finished part has settled.
constexpr int STRESS_ROUNDS = 2;
// From the numbers read on the stair; 0 = not read. Not valid if no round is complete.
struct StressRounds
{
    std::array<StressResult, STRESS_ROUNDS> round;
    int                                     used = -1;  // the round with the weaker effect, so that the part holds in both states
    bool                                    valid() const { return used >= 0; }
    double                                  effect = 1.; // for stress_balance_tension_effect
};
using StressNumbers = std::array<std::array<int, STRESS_STRIPS>, STRESS_ROUNDS>;
StressRounds evaluate_stress_rounds(const StressNumbers &numbers, double room, const StressMaterial &material);

// Mean of the measured value and the calculated one (1), weighted by their errors: a measurement that scatters a lot
// changes the formula only a little.
double weighted_effect(const StressEffect &effect);

}} // namespace Slic3r::Bluewhale
