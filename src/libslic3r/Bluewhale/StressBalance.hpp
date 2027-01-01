#pragma once

#include "StressCalibration.hpp"
#include "StressModel.hpp"

#include <memory>
#include <string>
#include <vector>

namespace Slic3r {
class Print;
class PrintConfig;

namespace Bluewhale {

// What the balance changes, relative to the values of the presets.
struct StressSettings
{
    double fan    = 0.3; // 0..1, upper limit outside overhangs
    double nozzle = 0.;  // deg C warmer
    double bed    = 0.;  // deg C warmer
};

struct StressLimits
{
    double target        = 0.18; // risk
    double room          = 24.;
    double bed           = 80.; // bed temperature of the preset
    double min_fan       = 0.;
    double max_nozzle    = 8.;
    double max_bed       = 5.;
    double tension_effect = 1.; // of the fan on the tension; measured effect / assumed effect
    double fan_effect    = 1.; // of the fan on the bond
    double nozzle_effect = 1.;
};

// The stress formula: factor on the risk at the reference conditions (room 24, bed 80, fan 30 %).
// Fitted to simulations of six parts (bluewhale/modell), for PETG.
double stress_factor(const StressSettings &settings, const StressLimits &limits);
// The smallest intervention that brings `risk` down to the target, or the strongest one if none does.
StressSettings choose_settings(double risk, double preset_fan, const StressLimits &limits);

// Rewrites the G-code of each layer after the cooling buffer: fan, nozzle and bed temperature, and optionally the speed
// and the flow of walls around overloaded places.
class StressBalance
{
public:
    // Returns null if the balance is off or does not apply to this print.
    static std::unique_ptr<StressBalance> create(const Print &print, double nozzle_temperature, double bed_temperature);

    std::string process_layer(std::string &&gcode);

    const StressSettings &settings() const { return m_settings; }
    double                risk_before() const { return m_risk; }
    double                risk_after() const { return m_risk_after; }

private:
    struct Part
    {
        StressField        field;
        double             z0 = 0.;
        std::vector<Vec2d> shifts; // of the instances, mm
    };
    // Slowdown 0..1 and overload 0/1 at a position in G-code coordinates
    double slowdown(double x, double y, double z) const;
    bool   overloaded(double x, double y, double z) const;
    double nozzle_offset(double z) const;
    double fan_limit(double z) const;

    std::vector<Part>   m_parts;
    StressLimits        m_limits;
    StressSettings      m_settings;
    double              m_strength      = 1.;
    double              m_risk          = 0.;
    double              m_risk_after    = 0.;
    double              m_max_slowdown  = 0.;
    double              m_corner_flow   = 0.; // share of extra material
    bool                m_aux_fan_off   = false;
    bool                m_change_nozzle = true;
    int                 m_max_nozzle_temperature = 0;
    // Calibration: one value per strip or segment of the test part. Fan in percent, nozzle as offset in deg C.
    bool                calibration_value(double y, double z, double &fan, double &nozzle) const;
    bool                m_calibration = false;
    StressTest          m_test = StressTest::Tension;
    double              m_fan_first = 0., m_fan_last = 0., m_nozzle_low = 0., m_nozzle_high = 0.;
    double              m_part_y = 0.; // front edge of the test part in G-code coordinates

    // State across layers
    double m_z = 0., m_x = 0., m_y = 0.;
    double m_feed = 0., m_sent_feed = 0.;
    double m_nozzle = 0., m_sent_nozzle = 0.;
    double m_bed = 0.;
    double m_fan = 0., m_sent_fan = 0.;
    bool   m_header_written = false, m_bed_sent = false;
    bool   m_wall = false, m_keep_fan = false;
};

} // namespace Bluewhale
} // namespace Slic3r
