#pragma once

#include <array>
#include <string>
#include <vector>

namespace Slic3r {
class PrintConfig;

namespace Bluewhale {

// What the stress model, the formula and the calibration need to know about a plastic. The defaults are PETG, to which the
// formula was fitted; the other materials change it by the ratios below.
struct StressMaterial
{
    double solid       = 80.;    // deg C, below this the plastic keeps tension
    double modulus     = 1650.;  // MPa, across the layers
    double expansion   = 6.5e-5; // 1/K
    double weld        = 31.3;   // MPa, perfectly welded layers
    double density     = 1270.;  // kg/m3
    double heat        = 1300.;  // J/kgK
    double conduction  = 0.2;    // W/mK
    double relaxed     = 0.45;   // part of the shrinkage that remains as elastic strain
    double bed         = 80.;    // deg C, usual bed and nozzle, for which everything is calculated
    double nozzle      = 235.;
    double min_fan     = 0.;     // 0..1, the balance goes no lower, because overhangs and edges would suffer
    // Effects relative to PETG: fan on the tension, fan on the bond, nozzle on the bond
    double fan_tension = 1.;
    double fan_bond    = 1.;
    double nozzle_bond = 1.;
    // Calibration: calculated lift in mm of the strips without, with half and with the full formula, at a room temperature of
    // 24 deg C, and the change of ln(lift) per deg C of the room
    std::array<double, 3> lift{3.26, 1.67, 0.37};
    double                lift_room = -0.031;

    bool   fitted = true; // the formula was fitted to this plastic; for others its values are less certain
    // Tension that a place builds up relative to the strength of its weld
    double severity() const;
};

// Finds the material by the type of a filament, such as "PLA", "PA6-CF" or "Silk PLA". Unknown types count as PETG.
StressMaterial stress_material(const std::string &filament_type);
// The filament that cracks most easily stands for all of them; the lowest fan speed is the highest one that any of them needs.
StressMaterial stress_material(const PrintConfig &config, const std::vector<unsigned int> &filaments);

} // namespace Bluewhale
} // namespace Slic3r
