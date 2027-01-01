#include "StressRisk.hpp"

#include "libslic3r/ExtrusionEntity.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/calib.hpp"

#include <boost/algorithm/string/predicate.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

namespace Slic3r { namespace Bluewhale {

namespace {

constexpr float PIECE = 2.f; // mm, a third of a cell of the model

bool outer_wall(const GCodeProcessorResult::MoveVertex &move)
{
    return move.type == EMoveType::Extrude && move.extrusion_role == erExternalPerimeter;
}

} // namespace

std::shared_ptr<StressRisk> StressRisk::create(const Print &print, const StressBalance *balance, double nozzle_temperature, double bed_temperature)
{
    const PrintConfig &cfg = print.config();
    if (print.calib_mode() != CalibMode::Calib_None || cfg.spiral_mode.value || cfg.belt_printer.value)
        return nullptr;
    for (unsigned int f : print.extruders())
        if (!boost::contains(cfg.filament_type.get_at(f), "PET"))
            return nullptr;

    auto out        = std::make_shared<StressRisk>();
    out->m_limits   = stress_limits(cfg, bed_temperature);
    out->m_nozzle   = nozzle_temperature;
    out->m_parts    = balance != nullptr ? balance->parts() : stress_parts(print, nozzle_temperature);
    if (balance != nullptr)
        out->m_settings.bed = balance->settings().bed;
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
