#pragma once

// BlueWhale: layer stress model. Native version of bluewhale/modell/spannung.py.
//
// 1) Heat: a wall column in Z. Each new layer is hot and cools through the fan, the room and the bed; the time the
//    seam stays above the glass transition gives the weld quality (0..1).
// 2) Stress: coarse voxel FEM, filled from the sliced walls and infill. Layers are activated one after another and
//    each shrinks from the glass transition to the ambient temperature at its height.
// 3) Risk = tension across the layers / strength of the weld.
//
// The constants of the plastic come from StressMaterial. They were fitted to simulations, not to measurements: places and
// comparisons count, not the absolute value.

#include "StressMaterial.hpp"

#include <array>
#include <functional>
#include <vector>

namespace Slic3r {
class PrintObject;

namespace Bluewhale {

struct StressConditions
{
    double room   = 24.;  // deg C
    double bed    = 80.;  // deg C
    double nozzle = 240.; // deg C
    double fan    = 0.3;  // 0..1
    StressMaterial material;

    StressConditions() = default;
    // The usual bed and nozzle of the material, for which the formula holds
    explicit StressConditions(const StressMaterial &m) : bed(m.bed), nozzle(m.nozzle + 5.), material(m) {}
};

// Risk per voxel in the coordinates of the PrintObject (mm), 1 = tension reaches the weld strength.
struct StressField
{
    std::array<int, 3>  size{0, 0, 0};
    double              cell = 6.;
    double              x0   = 0.;
    double              y0   = 0.;
    std::vector<float>  risk;
    std::vector<double> layer_risk; // largest (98th percentile) risk per voxel layer
    double              max_risk = 0.;
    // Force in N with which the part pulls at the plate while it is printed, per node of the bottom grid, (size[0] + 1) * (size[1] + 1).
    // The largest value over time; 0 where the part is pressed down.
    std::vector<float>  plate_pull;

    bool  empty() const { return risk.empty(); }
    float at(int x, int y, int z) const { return risk[size_t(z) * size[1] * size[0] + size_t(y) * size[0] + x]; }
    // Risk at a position; positions outside take the nearest voxel.
    float  sample(double x, double y, double z) const;
    double layer_risk_at(double z) const;
    // Multiplies every risk, to match the model to a measurement.
    void   scale(double factor);
};

// A part as the model sees it: fill grade 0..1 per voxel, and the layers as they cool.
struct StressInput
{
    struct Layer
    {
        double z    = 0.; // top, mm
        double time = 0.; // s
    };
    std::array<int, 3> size{0, 0, 0};
    double             cell = 6.;
    double             x0   = 0.;
    double             y0   = 0.;
    std::vector<float> fill;
    std::vector<Layer> layers;
};

using ThrowIfCanceled = std::function<void()>;

// Reads the sliced walls and the fill surfaces; valid once the fill surfaces are prepared. The constants belong to 6 mm
// cells; finer ones tell walls from infill, but only their comparison counts. In 6 mm cells the gaps of the stress
// relieved infill count as filled, because such cells cannot show what the gaps are good for.
StressInput make_stress_input(const PrintObject &object, double max_cell = 6.);
StressField compute_stress(const StressInput &input, const StressConditions &conditions, const ThrowIfCanceled &throw_if_canceled);

// Area in mm2 with which the first layer stands on the plate, per node like plate_pull
std::vector<double> plate_contact(const PrintObject &object, const StressField &field);
// Pull in MPa at each of these nodes, averaged over a spot around it; 0 where the part does not touch the plate.
std::vector<double> plate_stress(const StressField &field, const std::vector<double> &contact);

// Weld quality 0..1 of each layer.
std::vector<double> weld_quality(const std::vector<StressInput::Layer> &layers, const StressConditions &conditions);

} // namespace Bluewhale
} // namespace Slic3r
