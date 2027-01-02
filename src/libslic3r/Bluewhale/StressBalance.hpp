#pragma once

#include "StressCalibration.hpp"
#include "StressMaterial.hpp"
#include "StressModel.hpp"

#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/Point.hpp"

#include <memory>
#include <string>
#include <vector>

namespace Slic3r {
class Print;
class PrintConfig;
class PrintObject;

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
    double tension_effect = 1.; // of the whole formula; measured effect / assumed effect
    double fan_effect    = 1.; // of the fan on the bond
    double nozzle_effect = 1.;
    StressMaterial material;
};

// The part of the formula the user can set; the limits of nozzle and fan follow in StressBalance.
StressLimits stress_limits(const PrintConfig &config, double bed_temperature, const StressMaterial &material);

// The model of one object and where its copies stand.
struct StressPart
{
    StressField        field;
    double             z0 = 0.;
    BoundingBoxf       box;    // of the slices, mm; the grid of the field reaches further
    std::vector<Vec2d> shifts; // of the instances, mm
    const PrintObject *object = nullptr; // only valid while the print is
};
// Runs the model for every object at the reference conditions.
std::vector<StressPart> stress_parts(const Print &print, double nozzle_temperature, const StressMaterial &material);

// The stress formula: factor on the risk at the reference conditions (room 24, usual bed of the material, fan 30 %).
// Fitted to simulations of six parts (bluewhale/modell) in PETG; other materials scale its terms.
double stress_factor(const StressSettings &settings, const StressLimits &limits);
// The part of it that is tension and not bond: what pulls at the print bed
double tension_factor(const StressSettings &settings, const StressLimits &limits);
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
    const std::vector<StressPart> &parts() const { return m_parts; }

private:
    // Slowdown 0..1 and overload 0/1 at a position in G-code coordinates
    double slowdown(double x, double y, double z) const;
    bool   overloaded(double x, double y, double z) const;
    double nozzle_offset(double z) const;
    double fan_limit(double z) const;
    // Fan speed 0..255 at overhangs and bridges, where the filament asks for `fan`
    double bridge_fan(double fan) const;

    std::vector<StressPart> m_parts;
    StressLimits        m_limits;
    StressSettings      m_settings;
    double              m_strength      = 1.;
    double              m_risk          = 0.;
    double              m_risk_after    = 0.;
    double              m_max_slowdown  = 0.;
    double              m_corner_flow   = 0.; // share of extra material
    double              m_fan_cut       = 0.; // share of the fan speed that the formula takes away elsewhere
    bool                m_aux_fan_off   = false;
    bool                m_change_nozzle = true;
    int                 m_max_nozzle_temperature = 0;
    // Calibration: every object is a strip with a fan speed, nozzle and bed temperature of its own.
    struct Strip
    {
        double       share = 0.; // of the formula
        BoundingBoxf box;        // in G-code coordinates
    };
    // Cleans the nozzle and waits for the temperatures of the strip, next to it.
    std::string start_strip(const Strip &strip);
    bool                m_calibration = false;
    double              m_fan_first = 0., m_fan_last = 0.;
    std::vector<Strip>  m_strips;
    int                 m_strip = 0;
    double              m_first_layer_nozzle = 0., m_preset_bed = 0.;
    double              m_retraction = 0.;       // mm
    double              m_clean_x_max = 0.;      // right edge of the bed in G-code coordinates
    bool                m_clean = false;         // whether cleaning lines are possible
    bool                m_klipper = false;

    // State across layers
    double m_z = 0., m_x = 0., m_y = 0.;
    double m_feed = 0., m_sent_feed = 0.;
    double m_nozzle = 0., m_sent_nozzle = 0.;
    double m_bed = 0.;
    double m_fan = 0., m_sent_fan = 0.;
    bool   m_header_written = false, m_bed_sent = false;
    bool   m_wall = false, m_bridge = false;
};

} // namespace Bluewhale
} // namespace Slic3r
