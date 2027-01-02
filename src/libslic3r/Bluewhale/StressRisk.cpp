#include "StressRisk.hpp"

#include "libslic3r/ExtrusionEntity.hpp"
#include "libslic3r/ExtrusionEntityCollection.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/I18N.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/calib.hpp"
#include "libslic3r/format.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#undef L
#define L(s) Slic3r::I18N::translate(s)

namespace Slic3r { namespace Bluewhale {

namespace {

constexpr float PIECE = 2.f; // mm, a third of a cell of the model
// MPa, what a clean plate holds while it is warm. An estimate: it depends on plate, glue and filament, so the limit is up to the user.
constexpr double BED_HOLD = 5.;

bool outer_wall(const GCodeProcessorResult::MoveVertex &move)
{
    return move.type == EMoveType::Extrude && move.extrusion_role == erExternalPerimeter;
}

// Adds the area of a brim to the nodes at the edge of the part that it touches.
void add_brim(std::vector<double> &contact, const StressField &field, const ExtrusionEntityCollection &brim, const Vec2d &shift, double line_height)
{
    const std::vector<double> part = contact;
    const int                 nx = field.size[0], ny = field.size[1];
    for (const ExtrusionEntity *entity : brim.flatten().entities) {
        const Polyline line = entity->as_polyline();
        const double   width = line_height > 0. ? entity->min_mm3_per_mm() / line_height : 0.;
        for (size_t i = 1; i < line.points.size(); ++i) {
            const Vec2d  a = unscale(line.points[i - 1]) - shift, b = unscale(line.points[i]) - shift;
            const double length = (b - a).norm();
            const int    n      = std::max(1, int(std::ceil(length)));
            for (int k = 0; k < n; ++k) {
                const Vec2d p = a + (b - a) * ((k + 0.5) / n);
                // A thin brim peels off like tape: only what lies within one cell helps.
                int    best = -1;
                double distance = field.cell;
                const int cx = int(std::lround((p.x() - field.x0) / field.cell)), cy = int(std::lround((p.y() - field.y0) / field.cell));
                for (int y = std::max(0, cy - 1); y <= std::min(ny, cy + 1); ++y)
                    for (int x = std::max(0, cx - 1); x <= std::min(nx, cx + 1); ++x)
                        if (const double d = (p - Vec2d(field.x0 + x * field.cell, field.y0 + y * field.cell)).norm(); d < distance && part[size_t(y) * (nx + 1) + x] > 0.)
                            distance = d, best = y * (nx + 1) + x;
                if (best >= 0)
                    contact[best] += width * length / n;
            }
        }
    }
}

} // namespace

std::shared_ptr<StressRisk> StressRisk::create(const Print &print, const StressBalance *balance, double nozzle_temperature, double bed_temperature)
{
    const PrintConfig &cfg = print.config();
    if (print.calib_mode() != CalibMode::Calib_None || cfg.spiral_mode.value || cfg.belt_printer.value)
        return nullptr;

    auto out        = std::make_shared<StressRisk>();
    out->m_limits   = stress_limits(cfg, bed_temperature, stress_material(cfg, print.extruders()));
    out->m_nozzle   = nozzle_temperature;
    out->m_parts    = balance != nullptr ? balance->parts() : stress_parts(print, nozzle_temperature, out->m_limits.material);
    if (balance != nullptr) {
        out->m_settings.bed    = balance->settings().bed;
        out->m_settings.nozzle = balance->settings().nozzle;
    }
    out->m_check    = cfg.stress_check.value;
    out->m_balanced = balance != nullptr;
    if (out->m_check) {
        const StressNumbers numbers{{{cfg.stress_balance_number_1.value, cfg.stress_balance_number_2.value, cfg.stress_balance_number_3.value},
                                     {cfg.stress_balance_later_1.value, cfg.stress_balance_later_2.value, cfg.stress_balance_later_3.value}}};
        // Numbers of an older calibration model are not stored, only the effect they gave.
        out->m_calibrated = evaluate_stress_rounds(numbers, out->m_limits.room, out->m_limits.material).valid() ||
                            std::abs(cfg.stress_balance_tension_effect.value - 100.) > 0.5;
        out->m_pull_limit = cfg.stress_check_limit.value / 100.;
        for (const StressPart &part : out->m_parts)
            out->m_bases.push_back(base_of(print, part));
    }
    const Vec3d origin = print.get_plate_origin();
    for (StressPart &part : out->m_parts)
        for (Vec2d &shift : part.shifts)
            shift += Vec2d(origin.x(), origin.y());
    return out;
}

void StressRisk::read_fan(const std::vector<GCodeProcessorResult::MoveVertex> &moves)
{
    // The pull at one place comes from the layers above it, so the mean counts, not the fan at the place.
    double sum = 0., length = 0.;
    for (size_t i = 1; i < moves.size(); ++i)
        if (outer_wall(moves[i])) {
            const double l = (moves[i].position - moves[i - 1].position).norm();
            sum += l * std::pow(std::clamp(moves[i].fan_speed / 100., 0., 1.), 0.7);
            length += l;
        }
    if (length > 0.)
        m_settings.fan = std::pow(sum / length, 1. / 0.7);
}

double StressRisk::risk_at(const Vec3f &position) const
{
    double risk = 0.;
    for (const StressPart &part : m_parts)
        for (const Vec2d &shift : part.shifts) {
            const Vec2d p(position.x() - shift.x(), position.y() - shift.y());
            if (!part.field.empty() && part.box.contains(p))
                risk = std::max<double>(risk, part.field.sample(p.x(), p.y(), position.z() - part.z0));
        }
    return risk;
}

std::vector<StressRisk::Piece> StressRisk::pieces(const GCodeProcessorResult::MoveVertex &prev, const GCodeProcessorResult::MoveVertex &curr) const
{
    if (!outer_wall(curr))
        return {Piece{}};
    StressSettings settings = m_settings;
    settings.nozzle         = curr.temperature > 0.f ? curr.temperature - m_nozzle : 0.;
    const double factor     = stress_factor(settings, m_limits);
    const Vec3f  way        = curr.position - prev.position;
    const int    count      = std::max(1, int(std::ceil(way.norm() / PIECE)));
    const Vec3f  middle(0.f, 0.f, 0.5f * curr.height); // of the layer

    std::vector<Piece> out;
    for (int i = 0; i < count; ++i) {
        const bool at_risk = risk_at(prev.position + way * ((i + 0.5f) / count) - middle) * factor >= m_limits.target;
        if (out.empty() || out.back().at_risk != at_risk)
            out.push_back({1.f, at_risk});
        out.back().end = float(i + 1) / count;
    }
    return out;
}

StressRisk::Base StressRisk::base_of(const Print &print, const StressPart &part)
{
    Base out;
    const PrintObject *object = part.object;
    out.object = object->model_object()->name;
    const PrintObject *source = object->layers().empty() && object->get_shared_object() ? object->get_shared_object() : object;
    const StressField &field  = part.field;
    if (field.empty() || source->layers().empty() || object->config().raft_layers.value > 0)
        return out; // a part on a raft does not touch the bed
    std::vector<double> contact = plate_contact(*source, field);
    // A brim with a gap does not hold the part.
    if (object->config().brim_object_gap.value < 0.15 && !part.shifts.empty())
        if (const auto brim = print.brims_by_instance().find(ObjectInstanceID{object->id(), 0});
            brim != print.brims_by_instance().end())
            add_brim(contact, field, brim->second, part.shifts.front(), source->layers().front()->height);
    const std::vector<double> stress = plate_stress(field, contact);
    if (const auto worst = std::max_element(stress.begin(), stress.end()); worst != stress.end() && *worst > 0.) {
        const int at = int(worst - stress.begin()), row = field.size[0] + 1;
        auto side  = [](int at, int count) { return 3 * at < count ? -1 : 3 * at > 2 * count ? 1 : 0; };
        out.pull   = *worst;
        out.side_x = side(at % row, field.size[0]), out.side_y = side(at / row, field.size[1]);
    }
    return out;
}

std::vector<StressRisk::Finding> StressRisk::findings() const
{
    std::vector<Finding> out;
    const double         crack = stress_factor(m_settings, m_limits), pull = tension_factor(m_settings, m_limits);
    for (size_t i = 0; i < m_bases.size(); ++i) {
        const StressField &field = m_parts[i].field;
        Finding            f;
        f.object = m_bases[i].object;
        f.side_x = m_bases[i].side_x, f.side_y = m_bases[i].side_y;
        const auto worst = std::max_element(field.layer_risk.begin(), field.layer_risk.end());
        if (worst != field.layer_risk.end()) {
            f.crack   = *worst * crack;
            f.crack_z = (worst - field.layer_risk.begin() + 0.5) * field.cell;
        }
        f.pull = m_bases[i].pull * pull / BED_HOLD;
        if (f.crack >= m_limits.target + 0.005 || f.pull >= m_pull_limit)
            out.push_back(std::move(f));
    }
    return out;
}

std::string StressRisk::warning() const
{
    constexpr size_t           MOST = 5; // objects, more would not fit into the message
    const std::vector<Finding> found = findings();
    if (found.empty())
        return {};
    auto percent = [](double share) { return int(std::lround(100. * share)); };
    std::string out;
    for (size_t i = 0; i < std::min(MOST, found.size()); ++i) {
        const Finding &f = found[i];
        if (f.crack >= m_limits.target + 0.005)
            // TRN: %1% is the name of the part
            out += Slic3r::format(L("%1% can crack between two layers at a height of about %2% mm. Calculated crack risk: %3%%%, target: %4%%%."), f.object,
                                  int(std::lround(f.crack_z)), percent(f.crack), percent(m_limits.target)) + "\n";
        if (f.pull >= m_pull_limit) {
            out += Slic3r::format(L("%1% can come loose from the print bed. It pulls with about %2%%% of what a clean bed holds, your limit is %3%%%."), f.object,
                                  percent(f.pull), percent(m_pull_limit)) + " ";
            out += (f.side_y < 0 ? (f.side_x < 0 ? L("The front left corner is at risk.") : f.side_x > 0 ? L("The front right corner is at risk.") : L("The front edge is at risk.")) :
                    f.side_y > 0 ? (f.side_x < 0 ? L("The back left corner is at risk.") : f.side_x > 0 ? L("The back right corner is at risk.") : L("The back edge is at risk.")) :
                                   (f.side_x < 0 ? L("The left edge is at risk.") : f.side_x > 0 ? L("The right edge is at risk.") : L("The middle is at risk."))) + "\n";
        }
    }
    if (found.size() > MOST)
        out += L("More parts on this plate are at risk.") + "\n";
    if (!m_balanced)
        out += "\n" + (m_calibrated ? L("Recommended: turn on stress balancing for this print.") :
                                      L("Recommended: run the stress calibration once, and then turn on stress balancing for this print."));
    else if (!m_calibrated)
        out += "\n" + L("Recommended: run the stress calibration once, so that stress balancing fits your printer and your filament.");
    else
        out += "\n" + L("Stress balancing is already on. A brim, a warmer bed or a lower part helps further.");
    return out;
}

double StressRisk::share_of_outer_wall(const std::vector<GCodeProcessorResult::MoveVertex> &moves) const
{
    double at_risk = 0., total = 0.;
    for (size_t i = 1; i < moves.size(); ++i) {
        if (!outer_wall(moves[i]))
            continue;
        const double volume = (moves[i].position - moves[i - 1].position).norm() * moves[i].mm3_per_mm;
        total += volume;
        float begin = 0.f;
        for (const Piece &piece : pieces(moves[i - 1], moves[i])) {
            if (piece.at_risk)
                at_risk += volume * (piece.end - begin);
            begin = piece.end;
        }
    }
    return total > 0. ? at_risk / total : 0.;
}

}} // namespace Slic3r::Bluewhale
