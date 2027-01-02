#include "StressBalance.hpp"

#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/I18N.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/LocalesUtils.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintBase.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/calib.hpp"
#include "libslic3r/format.hpp"
#include "libslic3r/libslic3r.h"

#include <boost/algorithm/string/predicate.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#undef L
#define L(s) Slic3r::I18N::translate(s)

namespace Slic3r { namespace Bluewhale {

namespace {

constexpr double REFERENCE_FAN = 0.3;
constexpr double FIRST_Z       = 0.5;  // mm; below nothing changes, for the sake of bed adhesion
constexpr double BRAKE_RADIUS  = 24.;  // mm
constexpr double BRAKE_GAIN    = 2.;   // each percent of risk above the target slows down by 2 %
constexpr double MIN_SPEED     = 30.;  // mm/s
constexpr double MAX_BED       = 105.; // deg C
constexpr double BRIDGE_SHARE  = 0.5;  // a bridge sags without cooling, so its fan follows the formula only this much
constexpr double PIECE         = 3.;   // mm, long walls are divided into pieces of this length

// Value of a G-code word such as X12.3 before the comment
std::optional<double> word(std::string_view line, char letter)
{
    for (size_t i = 1; i < line.size() && line[i] != ';'; ++i)
        if (line[i] == letter && line[i - 1] == ' ') {
            size_t read = 0;
            return string_to_double_decimal_point(line.substr(i + 1), &read);
        }
    return std::nullopt;
}

std::string number(double v, int digits) { return float_to_string_decimal_point(v, digits); }

// Plastics that soften early lose their shape on a hotter bed, and many printers stop above 110 deg C.
double hottest_bed(const StressMaterial &material) { return material.solid < 80. ? material.solid + 5. : MAX_BED; }

} // namespace

double stress_factor(const StressSettings &s, const StressLimits &l)
{
    // The fan acts on the tension (0.784) and on the bond (0.21). Room and bed count by their share of the way down from the
    // temperature at which the plastic turns solid. The calibration measures fan, nozzle and bed together, so its result counts
    // for everything the balance changes.
    const StressMaterial &m     = l.material;
    const double          range = m.solid - 24.;
    return std::exp(-0.0188 + 1.8663 * std::log(std::max(5., m.solid - l.room) / range) +
                    (0.784 * m.fan_tension * l.tension_effect + 0.21 * m.fan_bond * l.fan_effect) * (std::pow(s.fan, 0.7) - std::pow(REFERENCE_FAN, 0.7)) -
                    0.0088 * m.nozzle_bond * l.nozzle_effect * l.tension_effect * s.nozzle - 0.0211 * 56. / range * (l.bed + s.bed * l.tension_effect - m.bed));
}

double tension_factor(const StressSettings &s, const StressLimits &l)
{
    const StressMaterial &m     = l.material;
    const double          range = m.solid - 24.;
    return std::exp(1.8663 * std::log(std::max(5., m.solid - l.room) / range) +
                    0.784 * m.fan_tension * l.tension_effect * (std::pow(s.fan, 0.7) - std::pow(REFERENCE_FAN, 0.7)) -
                    0.0211 * 56. / range * (l.bed + s.bed * l.tension_effect - m.bed));
}

StressSettings choose_settings(double risk, double preset_fan, const StressLimits &l)
{
    // Effort: 5 % less fan = 2 deg C nozzle = 2.5 deg C bed; the last 10 % of the fan count double. Above 30 %, the
    // fan is hardly needed, so reducing it comes first; materials that need more have a limit of their own.
    const double top = std::clamp(preset_fan, 0., 1.), low = std::min(top, l.min_fan);
    StressSettings best, strongest;
    double         best_effort = std::numeric_limits<double>::max(), lowest = best_effort;
    for (int f = 0; f <= 20; ++f) {
        const double fan = std::max(low, top - 0.05 * f);
        for (int t = 0; t <= int(l.max_nozzle); ++t)
            for (int b = 0; b <= int(l.max_bed); ++b) {
                const StressSettings s{fan, double(t), double(b)};
                const double value  = risk * stress_factor(s, l);
                const double effort = std::max(0., top - std::max(fan, REFERENCE_FAN)) + std::max(0., std::min(top, REFERENCE_FAN) - fan) * 5. + std::max(0., 0.1 - fan) * 5. + t / 8. + 0.1 * b;
                if (value <= l.target && effort < best_effort - 1e-9)
                    best = s, best_effort = effort;
                if (value < lowest - 1e-9)
                    strongest = s, lowest = value;
            }
    }
    return best_effort < std::numeric_limits<double>::max() ? best : strongest;
}

StressLimits stress_limits(const PrintConfig &cfg, double bed_temperature, const StressMaterial &material)
{
    StressLimits l;
    l.material       = material;
    l.target         = cfg.stress_balance_target.value / 100.;
    l.room           = cfg.stress_balance_room_temperature.value;
    l.bed            = bed_temperature;
    l.tension_effect = cfg.stress_balance_tension_effect.value / 100.;
    l.fan_effect     = cfg.stress_balance_fan_effect.value / 100.;
    l.nozzle_effect  = cfg.stress_balance_nozzle_effect.value / 100.;
    return l;
}

std::vector<StressPart> stress_parts(const Print &print, double nozzle_temperature, const StressMaterial &material)
{
    StressConditions reference(material);
    reference.nozzle = nozzle_temperature;
    std::vector<StressPart> out;
    for (const PrintObject *object : print.objects()) {
        const PrintObject *source = object->layers().empty() && object->get_shared_object() ? object->get_shared_object() : object;
        if (source->layers().empty())
            continue;
        StressPart part;
        part.field = compute_stress(make_stress_input(*source), reference, [&print]() { if (print.canceled()) throw CanceledException(); });
        part.field.scale(print.config().stress_balance_risk_scale.value / 100.);
        part.z0    = source->layers().front()->print_z - source->layers().front()->height;
        for (const Layer *layer : source->layers())
            if (!layer->lslices.empty()) {
                const BoundingBox slices = get_extents(layer->lslices);
                part.box.merge(BoundingBoxf(unscale(slices.min), unscale(slices.max)));
            }
        part.object = object;
        for (const PrintInstance &instance : object->instances())
            part.shifts.push_back(unscale(instance.shift_without_plate_offset()));
        out.push_back(std::move(part));
    }
    return out;
}

std::unique_ptr<StressBalance> StressBalance::create(const Print &print, double nozzle_temperature, double bed_temperature)
{
    const PrintConfig &cfg         = print.config();
    const bool         calibration = print.calib_mode() == CalibMode::Calib_Stress;
    if (!calibration && (!cfg.stress_balance.value || print.calib_mode() != CalibMode::Calib_None))
        return nullptr;
    if (cfg.spiral_mode.value || cfg.belt_printer.value)
        return nullptr;

    std::unique_ptr<StressBalance> out(new StressBalance());
    const std::vector<unsigned int> filaments = print.extruders();
    double preset_fan = 0.;
    for (unsigned int f : filaments)
        preset_fan = std::max(preset_fan, double(cfg.fan_max_speed.get_at(f)) / 100.);
    out->m_nozzle = out->m_sent_nozzle = nozzle_temperature;
    out->m_bed                         = bed_temperature;
    // One temperature per layer makes no sense with several tools that heat on their own.
    out->m_change_nozzle = cfg.nozzle_diameter.values.size() == 1;
    out->m_max_nozzle_temperature = std::numeric_limits<int>::max();
    for (unsigned int f : filaments)
        if (const int high = cfg.nozzle_temperature_range_high.get_at(f); high > 0)
            out->m_max_nozzle_temperature = std::min(out->m_max_nozzle_temperature, high);

    if (calibration) {
        const Calib_Params &params = print.calib_params();
        out->m_calibration = true;
        out->m_fan_first   = params.start;
        out->m_fan_last    = params.end;
        out->m_aux_fan_off = true;
        // Strips without, with half and with the full formula, from the front to the back
        for (const PrintObject *object : print.objects()) {
            const PrintObject *source = object->layers().empty() && object->get_shared_object() ? object->get_shared_object() : object;
            if (source->layers().empty())
                continue;
            BoundingBox slices;
            for (const Layer *layer : source->layers())
                slices.merge(get_extents(layer->lslices));
            for (const PrintInstance &instance : object->instances()) {
                const Vec2d shift = unscale(instance.shift_without_plate_offset());
                out->m_strips.push_back({0., BoundingBoxf(unscale(slices.min) + shift, unscale(slices.max) + shift)});
            }
        }
        std::sort(out->m_strips.begin(), out->m_strips.end(), [](const Strip &a, const Strip &b) { return a.box.min.y() < b.box.min.y(); });
        for (size_t i = 0; i < out->m_strips.size(); ++i)
            out->m_strips[i].share = stress_strip_share(std::min(int(i), STRESS_STRIPS - 1));
        const unsigned int filament = filaments.empty() ? 0 : filaments.front();
        const StressMaterial material = stress_material(cfg, filaments);
        out->m_settings.nozzle    = out->m_change_nozzle ? std::clamp(out->m_max_nozzle_temperature - nozzle_temperature, 0., STRESS_NOZZLE_LAST) : 0.;
        out->m_settings.bed       = std::clamp(hottest_bed(material) - bed_temperature, 0., STRESS_BED_LAST);
        out->m_first_layer_nozzle = cfg.nozzle_temperature_initial_layer.get_at(filament);
        out->m_preset_bed         = bed_temperature;
        out->m_retraction         = cfg.retraction_length.get_at(filament);
        out->m_clean              = cfg.use_relative_e_distances.value && !cfg.use_firmware_retraction.value;
        out->m_clean_x_max        = BoundingBoxf(cfg.printable_area.values).max.x();
        out->m_klipper            = cfg.gcode_flavor.value == gcfKlipper;
        return out;
    }

    StressLimits &l = out->m_limits;
    l               = stress_limits(cfg, bed_temperature, stress_material(cfg, filaments));
    l.min_fan       = std::max(cfg.stress_balance_min_fan.value / 100., l.material.min_fan);
    l.max_nozzle    = out->m_change_nozzle ? cfg.stress_balance_max_nozzle.value : 0.;
    l.max_nozzle    = std::max(0., std::min(l.max_nozzle, out->m_max_nozzle_temperature - nozzle_temperature));
    l.max_bed       = std::clamp(hottest_bed(l.material) - bed_temperature, 0., std::max(0., cfg.stress_balance_max_bed.value));
    out->m_strength     = cfg.stress_balance_strength.value / 100.;
    out->m_max_slowdown = cfg.stress_balance_slowdown.value / 100.;
    out->m_corner_flow  = cfg.use_relative_e_distances.value ? cfg.stress_balance_corner_flow.value / 100. : 0.;
    out->m_aux_fan_off  = cfg.stress_balance_aux_fan_off.value;

    out->m_parts = stress_parts(print, nozzle_temperature, l.material);
    for (const StressPart &part : out->m_parts)
        out->m_risk = std::max(out->m_risk, part.field.max_risk);

    StressSettings s = choose_settings(out->m_risk, preset_fan, l);
    const double base = std::min(preset_fan, 1.);
    s.fan    = std::clamp(base - (base - s.fan) * out->m_strength, std::min(base, l.min_fan), 1.);
    s.bed    = std::min(std::round(s.bed * out->m_strength), l.max_bed);
    s.nozzle = std::min(std::round(s.nozzle * out->m_strength), l.max_nozzle);
    out->m_settings   = s;
    out->m_fan_cut    = base > 0. ? std::clamp(1. - s.fan / base, 0., 1.) : 0.;
    out->m_risk_after = out->m_risk * stress_factor(s, l);
    out->m_risk *= stress_factor({base, 0., 0.}, l); // with the values of the presets
    if (out->m_risk_after > l.target + 0.005)
        const_cast<Print&>(print).active_step_add_warning(PrintStateBase::WarningLevel::NON_CRITICAL,
            Slic3r::format(L("Stress balancing: the calculated crack risk falls from %1%%% to %2%%%, but stays above the target of %3%%%. "
                             "A lower or divided part helps more than further settings."),
                           int(std::lround(out->m_risk * 100.)), int(std::lround(out->m_risk_after * 100.)), int(std::lround(l.target * 100.))));
    return out;
}

double StressBalance::slowdown(double x, double y, double z) const
{
    double out = 0.;
    for (const StressPart &part : m_parts)
        for (const Vec2d &shift : part.shifts) {
            const StressField &f  = part.field;
            const double       px = x - shift.x(), py = y - shift.y(), pz = z - part.z0;
            if (px < f.x0 - 1. || py < f.y0 - 1. || px > f.x0 + f.size[0] * f.cell + 1. || py > f.y0 + f.size[1] * f.cell + 1.)
                continue;
            // The overloaded place itself keeps its speed, only the way to and from it slows down.
            if (f.sample(px, py, pz) >= m_limits.target)
                return 0.;
            const int n  = int(std::ceil(BRAKE_RADIUS / f.cell));
            const int cx = int((px - f.x0) / f.cell), cy = int((py - f.y0) / f.cell), cz = int(pz / f.cell);
            for (int k = std::max(0, cz - n); k <= std::min(f.size[2] - 1, cz + n); ++k)
                for (int j = std::max(0, cy - n); j <= std::min(f.size[1] - 1, cy + n); ++j)
                    for (int i = std::max(0, cx - n); i <= std::min(f.size[0] - 1, cx + n); ++i)
                        if ((sqr(i - cx) + sqr(j - cy) + sqr(k - cz)) * sqr(f.cell) <= sqr(BRAKE_RADIUS) + 1.)
                            out = std::max(out, (double(f.at(i, j, k)) - m_limits.target) * BRAKE_GAIN);
        }
    return std::min(out, m_max_slowdown);
}

bool StressBalance::overloaded(double x, double y, double z) const
{
    for (const StressPart &part : m_parts)
        for (const Vec2d &shift : part.shifts) {
            const double px = x - shift.x() - part.field.x0, py = y - shift.y() - part.field.y0;
            if (px >= 0. && py >= 0. && px <= part.field.size[0] * part.field.cell && py <= part.field.size[1] * part.field.cell &&
                part.field.sample(x - shift.x(), y - shift.y(), z - part.z0) >= m_limits.target)
                return true;
        }
    return false;
}

double StressBalance::nozzle_offset(double z) const
{
    if (!m_change_nozzle || z <= FIRST_Z)
        return 0.;
    if (m_calibration)
        return m_strips.empty() ? 0. : std::round(m_settings.nozzle * m_strips[m_strip].share);
    // Only as warm as this height needs; the neighbours count too, because the nozzle takes time to follow.
    double risk = 0.;
    for (const StressPart &part : m_parts)
        for (double d : {-part.field.cell, 0., part.field.cell})
            risk = std::max(risk, part.field.layer_risk_at(z - part.z0 + d));
    StressSettings s = m_settings;
    for (s.nozzle = 0.; s.nozzle < m_settings.nozzle && risk * stress_factor(s, m_limits) > m_limits.target;)
        s.nozzle += 1.;
    return std::min(s.nozzle, m_settings.nozzle);
}

double StressBalance::fan_limit(double z) const
{
    if (z <= FIRST_Z)
        return 1.;
    return m_settings.fan;
}

double StressBalance::bridge_fan(double fan) const
{
    if (m_z <= FIRST_Z)
        return fan;
    double cut = m_fan_cut;
    if (m_calibration && m_fan_first > 0.)
        cut = m_strips.empty() ? 0. : (1. - m_fan_last / m_fan_first) * m_strips[m_strip].share;
    return std::round(fan * (1. - BRIDGE_SHARE * cut));
}

std::string StressBalance::start_strip(const Strip &strip)
{
    constexpr double LINE_Z = 0.25, LINE_GAP = 1.2; // mm
    const double     x = strip.box.max.x() + 0.5 * STRESS_CLEAN_WIDTH, y0 = strip.box.min.y(), y1 = strip.box.max.y();
    const double     z = STRESS_DECK_Z + 9.; // above the finished strips
    const std::string up = "G1 Z" + number(z, 2) + " F600\n";
    const bool        room = x + LINE_GAP + 1. <= m_clean_x_max;

    // The nozzle waits next to the strips, because it may ooze.
    std::string out = "; stress balance: strip with " + number(strip.share * 100., 0) + " % of the formula\nM107\n" + up;
    if (room)
        out += "G1 X" + number(x, 3) + " Y" + number(y0, 3) + " F9000\n";
    if (m_preset_bed > 0.)
        out += "M190 S" + number(m_preset_bed + m_settings.bed * strip.share, 1) + "\n";
    // M109 of Klipper waits until the temperature has settled, which took ten minutes on a nozzle that swings a little.
    const std::string nozzle = number(m_first_layer_nozzle, 0);
    out += m_klipper ? "M104 S" + nozzle + "\nTEMPERATURE_WAIT SENSOR=extruder MINIMUM=" + number(m_first_layer_nozzle - 2., 0) + " MAXIMUM=" +
                           number(m_first_layer_nozzle + 3., 0) + "\n" :
                       "M109 S" + nozzle + "\n";
    if (room && m_clean) {
        out += ";TYPE:Custom\nG1 Z" + number(LINE_Z, 2) + " F600\nG1 E" + number(m_retraction, 3) + " F1800\n";
        out += "G1 Y" + number(y1, 3) + " E2 F900\nG1 X" + number(x + LINE_GAP, 3) + " F9000\nG1 Y" + number(y0, 3) + " E1.2 F900\n";
        out += "G1 E-" + number(m_retraction, 3) + " F1800\nG1 Y" + number(y1, 3) + " F9000\n" + up;
    }
    m_sent_fan    = 0.;
    m_nozzle      = m_sent_nozzle = m_first_layer_nozzle;
    m_sent_feed   = 0.;
    return out;
}

std::string StressBalance::process_layer(std::string &&gcode)
{
    if (gcode.empty())
        return std::move(gcode);
    CNumericLocalesSetter locales;

    std::string out;
    out.reserve(gcode.size() + 512);
    if (m_calibration && m_strips.size() > 1) {
        // Each layer belongs to one strip, which the first extrusion tells.
        double y = m_y;
        for (size_t pos = 0; pos < gcode.size();) {
            const size_t           end = std::min(gcode.find('\n', pos), gcode.size());
            const std::string_view line(gcode.data() + pos, end - pos);
            pos = end + 1;
            if (!boost::starts_with(line, "G1 "))
                continue;
            y = word(line, 'Y').value_or(y);
            if (word(line, 'E').value_or(0.) > 0. && word(line, 'Y')) {
                int strip = 0;
                for (size_t i = 1; i < m_strips.size(); ++i)
                    if (std::abs(y - m_strips[i].box.center().y()) < std::abs(y - m_strips[strip].box.center().y()))
                        strip = int(i);
                if (strip != m_strip) {
                    m_strip = strip;
                    out     = start_strip(m_strips[strip]);
                }
                break;
            }
        }
    }

    // The lowest fan value while extruding is the basic cooling of the layer. Higher ones are for overhangs inside
    // normal walls, and are lowered less.
    double basic = -1.;
    {
        double fan = m_fan;
        for (size_t pos = 0; pos < gcode.size();) {
            const size_t           end = std::min(gcode.find('\n', pos), gcode.size());
            const std::string_view line(gcode.data() + pos, end - pos);
            if (boost::starts_with(line, "M106 S") || boost::starts_with(line, "M106 P1 S"))
                fan = word(line, 'S').value_or(0.);
            else if (boost::starts_with(line, "M107"))
                fan = 0.;
            else if (fan > 0. && boost::starts_with(line, "G1 ") && word(line, 'E').value_or(0.) > 0. && (word(line, 'X') || word(line, 'Y')) &&
                     (basic < 0. || fan < basic))
                basic = fan;
            pos = end + 1;
        }
    }

    auto emit = [&out](std::string_view line) { out.append(line), out.push_back('\n'); };
    auto wanted_fan = [&]() {
        if (m_calibration) {
            const double fan = m_fan_first + (m_fan_last - m_fan_first) * (m_strips.empty() ? 0. : m_strips[m_strip].share);
            return m_z <= FIRST_Z ? m_fan : m_bridge ? bridge_fan(m_fan) : std::round(std::clamp(fan / 100., 0., 1.) * 255.);
        }
        if (m_fan <= 0.)
            return m_fan;
        if (m_bridge || (basic > 0. && m_fan > basic + 1.))
            return bridge_fan(m_fan);
        return std::min(m_fan, std::round(fan_limit(m_z) * 255.));
    };
    auto send_feed = [&](std::string line, double feed) {
        // Replaces or adds the F word so that the printer moves at `feed`.
        const size_t comment = line.find(';');
        std::string  tail    = comment == std::string::npos ? std::string() : " " + line.substr(comment);
        if (comment != std::string::npos)
            line.erase(comment);
        const size_t f = line.find(" F");
        const bool   had = f != std::string::npos;
        if (had)
            line.erase(f, line.find(' ', f + 1) == std::string::npos ? std::string::npos : line.find(' ', f + 1) - f);
        while (!line.empty() && line.back() == ' ')
            line.pop_back();
        if (had || std::abs(feed - m_sent_feed) > 0.5)
            line += " F" + number(feed, 0);
        m_sent_feed = feed;
        emit(line + tail);
    };

    for (size_t pos = 0; pos < gcode.size();) {
        const size_t           end = std::min(gcode.find('\n', pos), gcode.size());
        const std::string_view line(gcode.data() + pos, end - pos);
        pos = end + 1;

        if (!line.empty() && line.front() == ';') {
            std::string_view type;
            if (boost::starts_with(line, ";TYPE:"))
                type = line.substr(6);
            else if (boost::starts_with(line, "; FEATURE: "))
                type = line.substr(11);
            if (!type.empty()) {
                m_wall     = type == "Outer wall" || type == "Inner wall";
                m_bridge   = type == "Overhang wall" || type == "Bridge" || type == "Internal Bridge";
            }
            if (boost::starts_with(line, ";Z:"))
                m_z = string_to_double_decimal_point(line.substr(3));
            else if (boost::starts_with(line, "; Z_HEIGHT: "))
                m_z = string_to_double_decimal_point(line.substr(12));
            emit(line);
            if (!m_header_written && boost::starts_with(line, ";LAYER_CHANGE")) {
                m_header_written = true;
                if (m_calibration)
                    emit("; stress balance: calibration, fan " + number(m_fan_first, 0) + " to " + number(m_fan_last, 0) + " %, nozzle up to +" +
                         number(m_settings.nozzle, 0) + ", bed up to +" + number(m_settings.bed, 0));
                else
                    emit("; stress balance: risk " + number(m_risk * 100., 0) + " % -> " + number(m_risk_after * 100., 0) + " %, fan " +
                         number(m_settings.fan * 100., 0) + " %, nozzle up to +" + number(m_settings.nozzle, 0) + ", bed +" +
                         number(m_settings.bed, 0));
            }
            continue;
        }

        if (boost::starts_with(line, "M106 S") || boost::starts_with(line, "M106 P1 S")) {
            m_fan = word(line, 'S').value_or(0.);
            if (m_fan <= 0.) {
                m_sent_fan = 0.;
                emit(line);
            }
            continue; // sent before the next move, when the kind of line is known
        }
        if (boost::starts_with(line, "M107")) {
            m_fan = m_sent_fan = 0.;
            emit(line);
            continue;
        }
        if (boost::starts_with(line, "M106 P2 ") && m_aux_fan_off && m_z > FIRST_Z) {
            emit("M106 P2 S0");
            continue;
        }
        if (boost::starts_with(line, "M140 S")) {
            m_bed = word(line, 'S').value_or(0.);
            if (m_bed > 0. && m_calibration && !m_strips.empty()) {
                emit("M140 S" + number(m_bed + m_settings.bed * m_strips[m_strip].share, 1));
                continue;
            }
            if (m_bed > 0. && m_bed_sent) {
                emit("M140 S" + number(m_bed + m_settings.bed, 0));
                continue;
            }
        }
        if (boost::starts_with(line, "M104 S") || boost::starts_with(line, "M109 S")) {
            const double value = word(line, 'S').value_or(0.);
            if (value >= 150.) {
                m_nozzle      = value;
                m_sent_nozzle = std::min<double>(m_nozzle + nozzle_offset(m_z), std::max<double>(m_nozzle, m_max_nozzle_temperature));
                emit(std::string(line.substr(0, 6)) + number(m_sent_nozzle, 0) + (m_sent_nozzle != value ? " ; stress balance" : ""));
                continue;
            }
        }

        const bool move = line.size() > 3 && line[0] == 'G' && line[1] >= '0' && line[1] <= '3' && line[2] == ' ';
        if (!move) {
            emit(line);
            continue;
        }

        const double x = word(line, 'X').value_or(m_x), y = word(line, 'Y').value_or(m_y);
        if (!m_bed_sent && m_z > FIRST_Z && !m_calibration) {
            m_bed_sent = true;
            if (m_settings.bed > 0. && m_bed > 0.)
                emit("M140 S" + number(m_bed + m_settings.bed, 0) + " ; stress balance");
        }
        if (m_change_nozzle && m_nozzle >= 150.) {
            const double nozzle = std::min<double>(m_nozzle + nozzle_offset(m_z), std::max<double>(m_nozzle, m_max_nozzle_temperature));
            if (std::abs(nozzle - m_sent_nozzle) >= 0.5) {
                m_sent_nozzle = nozzle;
                emit("M104 S" + number(nozzle, 0) + " ; stress balance");
            }
        }
        if (const double fan = wanted_fan(); std::abs(fan - m_sent_fan) >= 0.5) {
            m_sent_fan = fan;
            emit("M106 S" + number(fan, 0));
        }

        if (const auto f = word(line, 'F'))
            m_feed = *f;
        const double length = std::hypot(x - m_x, y - m_y), e = word(line, 'E').value_or(0.);
        const bool   act    = m_wall && e > 0. && length > 0. && m_feed > 0. && m_z > FIRST_Z && !m_calibration;
        if (!act || (m_max_slowdown <= 0. && m_corner_flow <= 0.)) {
            if (m_max_slowdown > 0. && m_sent_feed != m_feed)
                send_feed(std::string(line), m_feed);
            else {
                m_sent_feed = m_feed;
                emit(line);
            }
        } else {
            // Arcs stay whole; straight lines are divided so that only the part near the place changes.
            const int pieces = line[1] == '1' ? std::max(1, int(length / PIECE)) : 1;
            struct Run { double speed; bool flow; int count; };
            std::vector<Run> runs;
            for (int i = 0; i < pieces; ++i) {
                const double t = (i + 0.5) / pieces, px = m_x + (x - m_x) * t, py = m_y + (y - m_y) * t;
                const double speed = m_max_slowdown > 0. ? 1. - slowdown(px, py, m_z) : 1.;
                const bool   flow  = m_corner_flow > 0. && overloaded(px, py, m_z);
                if (!runs.empty() && std::abs(runs.back().speed - speed) < 0.01 && runs.back().flow == flow)
                    ++runs.back().count;
                else
                    runs.push_back({speed, flow, 1});
            }
            auto feed = [this](double speed) { return std::min(m_feed, std::max(MIN_SPEED * 60., m_feed * speed)); };
            if (runs.size() == 1 && !runs.front().flow)
                send_feed(std::string(line), feed(runs.front().speed));
            else if (line[1] != '1' || runs.size() == 1) {
                std::string  changed(line);
                const size_t at   = changed.find(" E") + 2;
                const size_t stop = std::min(changed.find_first_of(" ;", at), changed.size());
                changed.replace(at, stop - at, number(e * (runs.front().flow ? 1. + m_corner_flow : 1.), 5));
                send_feed(changed, feed(runs.front().speed));
            } else {
                int done = 0;
                for (const Run &run : runs) {
                    done += run.count;
                    const double t = double(done) / pieces;
                    send_feed("G1 X" + number(m_x + (x - m_x) * t, 3) + " Y" + number(m_y + (y - m_y) * t, 3) + " E" +
                                  number(e * run.count / pieces * (run.flow ? 1. + m_corner_flow : 1.), 5),
                              feed(run.speed));
                }
            }
        }
        m_x = x;
        m_y = y;
    }
    return out;
}

}} // namespace Slic3r::Bluewhale
