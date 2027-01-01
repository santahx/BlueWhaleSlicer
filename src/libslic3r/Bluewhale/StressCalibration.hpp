#pragma once

#include <array>
#include <vector>

namespace Slic3r { namespace Bluewhale {

// The prints of the stress calibration. Stored in Calib_Params::test_model.
enum class StressTest : int {
    Tension = 0, // strips that bend: how strongly the fan raises the tension
    Bond    = 1, // columns that are broken: how fan and nozzle change the bond between the layers
    Formula = 2  // both in one print: everything in the stress formula that can be measured
};

// Geometry of resources/calib/stress_balance/stress_strips.stl (bluewhale/modell/stress_strips.py)
constexpr int    STRESS_STRIPS       = 5;
constexpr double STRESS_STRIP_PITCH  = 24.;  // mm, in Y
constexpr double STRESS_STRIP_FIRST  = 12.5; // mm from the front edge of the part to the middle of the first strip
constexpr double STRESS_STRIP_Z      = 11.;  // mm, above this each strip has its own fan speed (the legs end at 12 mm)
constexpr double STRESS_STRIP_SPEED  = 100.; // mm/s; the calculated bend holds for this speed

// Geometry of resources/calib/stress_balance/stress_test.stl (bluewhale/modell/stress_test.py)
constexpr int    STRESS_BOND_SEGMENTS = 4;
constexpr int    STRESS_BOND_COLUMNS  = 4;
constexpr double STRESS_BOND_SEGMENT  = 12.; // mm
constexpr double STRESS_BOND_SPEED    = 35.; // mm/s, above the foot
// High or low value per segment, from the bottom. Fan and nozzle vary independently of each other, and the fan also
// independently of the height; the evaluation takes the height out of the nozzle values.
constexpr std::array<bool, STRESS_BOND_SEGMENTS> STRESS_BOND_FAN_HIGH{true, false, false, true};
constexpr std::array<bool, STRESS_BOND_SEGMENTS> STRESS_BOND_NOZZLE_HIGH{true, false, true, false};

// Geometry of resources/calib/stress_balance/stress_formula.stl (bluewhale/modell/stress_formula.py): the strips, and behind
// them the columns on blocks as high as the strips, so that the nozzle temperature changes only after the strips are done.
constexpr double STRESS_FORMULA_BASE = 16.; // mm
// Whether a distance from the front edge belongs to the columns
constexpr bool   stress_formula_column(double y) { return y > STRESS_STRIP_FIRST + (STRESS_STRIPS - 0.6) * STRESS_STRIP_PITCH; }

// Strip at a distance from the front edge of the part
int    stress_strip(double y);
// Fan speed of a strip, in the unit of first and last
double stress_strip_fan(int strip, double first, double last);
int    stress_bond_segment(double z);

struct StressEffect
{
    bool   valid  = false;
    double effect = 1.; // measured effect / effect assumed by the formula
    double error  = 0.; // standard error of effect, from the scatter of the values
};

// `gaps[i]` is the gap in mm below the middle of strip i; 0 = not measured. Fan values in percent.
StressEffect evaluate_stress_strips(double first_fan, double last_fan, double room, const std::vector<double> &gaps);

struct StressBondResult
{
    StressEffect fan, nozzle;
};
// `grams[segment][column]` is the breaking load; 0 = not measured. Fan values in percent, nozzle values in deg C.
StressBondResult evaluate_stress_bond(double fan_low, double fan_high, double nozzle_low, double nozzle_high,
                                      const std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> &grams);

// What was printed, and where
struct StressFormulaRange
{
    double fan_first = 0., fan_last = 60.;    // percent, strips 1 to 5, and low and high for the columns
    double nozzle_low = -10., nozzle_high = 10.; // deg C, offsets
    double nozzle = 240.;                     // deg C, of the filament
    double room   = 24.;                      // deg C
};

struct StressFormulaResult
{
    bool         valid = false;
    StressEffect tension, fan, nozzle; // as measured
    StressEffect risk;                 // measured crack risk / calculated one at 30 % fan and the temperature of the filament
};
StressFormulaResult evaluate_stress_formula(const StressFormulaRange &range, const std::vector<double> &gaps,
                                            const std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> &grams);

// Mean of the measured value and the calculated one (1), weighted by their errors: a measurement that scatters a lot
// changes the formula only a little.
double weighted_effect(const StressEffect &effect);

}} // namespace Slic3r::Bluewhale
