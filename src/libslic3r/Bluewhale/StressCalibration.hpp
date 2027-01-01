#pragma once

#include <vector>

namespace Slic3r { namespace Bluewhale {

// Geometry of the break test part in resources/calib/stress_balance (see bluewhale/modell/stress_test.py):
// two columns with a notch every SEGMENT mm, each segment printed with its own value.
constexpr double STRESS_TEST_FOOT     = 0.;  // mm, first segment starts here
constexpr double STRESS_TEST_SEGMENT  = 12.; // mm
constexpr int    STRESS_TEST_SEGMENTS = 6;   // in the stored model; cut to the number needed

// Number of segments for a range, 1 to STRESS_TEST_SEGMENTS
int stress_test_segments(double start, double end, double step);
// Segment at a height, the last one also above the part; -1 if there is none
int stress_test_segment(double z, int segments);

struct StressTestResult
{
    bool   valid  = false;
    double effect = 1.;  // measured effect / effect assumed by the formula
    double best   = 0.;  // value with the highest breaking load
    double fit    = 0.;  // coefficient of determination, 0..1
};
// `grams[i]` is the breaking load of the segment printed with start + i * step; 0 = not measured.
// Nozzle values are offsets in deg C, fan values percent.
StressTestResult evaluate_stress_test(bool nozzle, double start, double step, const std::vector<double> &grams);

}} // namespace Slic3r::Bluewhale
