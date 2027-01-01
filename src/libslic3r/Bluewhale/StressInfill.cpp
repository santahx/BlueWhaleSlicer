#include "StressInfill.hpp"
#include "StressMaterial.hpp"
#include "StressModel.hpp"

#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Geometry.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Polygon.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintBase.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/Surface.hpp"
#include "libslic3r/libslic3r.h"

#include <boost/log/trivial.hpp>
#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace Slic3r { namespace Bluewhale {

namespace {

// The gap also covers the walls this close to an endangered place. Gaps at single spots do nothing, because the infill
// around them takes over the pull.
constexpr double REACH = 12.; // mm
// The check needs cells that tell a wall from the infill behind it. In coarser ones the gap only makes the wall look thin.
constexpr double CHECK_CELL  = 2.; // mm
constexpr size_t CHECK_CELLS = 200000; // about half a minute
// Cells filled more than this contain a wall.
constexpr double WALL_FILL = 0.35;
// The gap has to lower the highest risk of the walls by this share, otherwise the infill stays as it is.
constexpr double WORTH = 0.01;

Polygon rectangle(double x0, double y0, double x1, double y1)
{
    return Polygon({Point::new_scale(x0, y0), Point::new_scale(x1, y0), Point::new_scale(x1, y1), Point::new_scale(x0, y1)});
}

// Surroundings of all places above the threshold, seen from above. The gap runs over the whole height there.
Polygons endangered_area(const StressField &field, double threshold)
{
    Polygons out;
    for (int y = 0; y < field.size[1]; ++y)
        for (int x = 0; x < field.size[0]; ++x)
            for (int z = 0; z < field.size[2]; ++z)
                if (field.at(x, y, z) > threshold) {
                    out.push_back(rectangle(field.x0 + x * field.cell - 0.1, field.y0 + y * field.cell - 0.1,
                                            field.x0 + (x + 1) * field.cell + 0.1, field.y0 + (y + 1) * field.cell + 0.1));
                    break;
                }
    return out.empty() ? out : offset(union_(out), scaled<float>(REACH));
}

// Stripes in which the infill still reaches the wall. They stay at the same place on all layers, so they stand on
// each other, and cross walls along X and Y as well as most others.
Polygons contact_stripes(const BoundingBox &bbox, double contact)
{
    constexpr double period = 12.; // mm
    const double     angle  = Geometry::deg2rad(32.);
    Polygons         out;
    if (contact <= 0.)
        return out;
    const Vec2d  c      = unscale(bbox.center());
    const double radius = unscale<double>(bbox.size().cast<double>().norm()) / 2. + period;
    for (double s = -std::ceil(radius / period) * period; s < radius; s += period) {
        Polygon stripe = rectangle(s, -radius, s + period * contact, radius);
        stripe.rotate(angle);
        stripe.translate(Point::new_scale(c.x(), c.y()));
        out.push_back(std::move(stripe));
    }
    return out;
}

bool relieved(const PrintRegionConfig &cfg)
{
    return cfg.stress_infill.value && cfg.stress_infill_gap.value > 0. && cfg.sparse_infill_density.value > 0. &&
           cfg.sparse_infill_density.value < 100.;
}

// Highest risk of the cells that are walls in `reference`. A torn infill line does no harm.
double highest_wall_risk(const StressInput &input, const StressInput &reference, const StressConditions &conditions, const ThrowIfCanceled &canceled)
{
    const StressField  field = compute_stress(input, conditions, canceled);
    const size_t       layer = size_t(field.size[0]) * field.size[1];
    double             out   = 0.;
    std::vector<float> walls;
    for (int z = 0; z < field.size[2]; ++z) {
        walls.clear();
        for (size_t i = z * layer; i < (z + 1) * layer; ++i)
            if (reference.fill[i] > WALL_FILL)
                walls.push_back(field.risk[i]);
        if (walls.empty())
            continue;
        const auto it = walls.begin() + walls.size() * 98 / 100;
        std::nth_element(walls.begin(), it, walls.end());
        out = std::max(out, double(*it));
    }
    return out;
}

// Cuts the gaps. Returns false if nothing changed.
bool cut_infill(PrintObject &object, const StressField &field, const ThrowIfCanceled &canceled)
{
    bool        changed = false;
    const auto &layers  = object.layers();
    BoundingBox bbox;
    for (const Layer *layer : layers)
        for (const ExPolygon &e : layer->lslices)
            bbox.merge(get_extents(e.contour));

    for (size_t region_id = 0; region_id < object.num_printing_regions(); ++region_id) {
        const PrintRegionConfig &cfg = object.printing_region(region_id).config();
        if (!relieved(cfg))
            continue;
        const Polygons danger = diff(endangered_area(field, cfg.stress_infill_threshold.value / 100.),
                                     contact_stripes(bbox, cfg.stress_infill_contact.value / 100.));
        if (danger.empty())
            continue;

        // What the infill loses on each layer, without regard to the layers above.
        std::vector<ExPolygons> sparse(layers.size()), gaps(layers.size());
        tbb::parallel_for(tbb::blocked_range<size_t>(0, layers.size()), [&](const tbb::blocked_range<size_t> &range) {
            for (size_t i = range.begin(); i < range.end(); ++i) {
                canceled();
                const LayerRegion *region = layers[i]->regions()[region_id];
                for (const Surface &s : region->fill_surfaces.surfaces)
                    if (s.surface_type == stInternal || s.surface_type == stInternalVoid)
                        sparse[i].push_back(s.expolygon);
                if (sparse[i].empty())
                    continue;
                // The gap is measured from the walls, not from the solid infill next to the sparse infill.
                gaps[i] = intersection_ex(diff(to_polygons(region->fill_expolygons),
                                               offset(region->fill_expolygons, -scaled<float>(cfg.stress_infill_gap.value))),
                                          danger);
            }
        });
        if (std::all_of(gaps.begin(), gaps.end(), [](const ExPolygons &g) { return g.empty(); }))
            continue;

        // From the top down: the sparse infill has to carry whatever is printed on it, and may lean out towards the
        // wall by at most 45 degrees. So below solid layers the gap closes again.
        ExPolygons above; // everything printed on layer i + 1
        for (size_t i = layers.size(); i-- > 0;) {
            canceled();
            ExPolygons printed = layers[i]->lslices;
            if (!gaps[i].empty()) {
                ExPolygons open = intersection_ex(gaps[i], sparse[i]);
                if (!above.empty())
                    open = diff_ex(open, offset_ex(intersection_ex(above, sparse[i]), -scaled<float>(layers[i + 1]->height)));
                if (!open.empty()) {
                    printed = diff_ex(printed, open);
                    // Slivers would only tear the pattern apart.
                    open = opening_ex(open, scaled<float>(0.2));
                }
                if (!open.empty()) {
                    SurfaceCollection &fill = layers[i]->regions()[region_id]->fill_surfaces;
                    Surfaces           kept;
                    for (const Surface &s : fill.surfaces)
                        if (s.surface_type == stInternal)
                            for (ExPolygon &e : opening_ex(diff_ex(ExPolygons{s.expolygon}, open), scaled<float>(0.2)))
                                kept.emplace_back(s, std::move(e));
                        else
                            kept.push_back(s);
                    fill.surfaces = std::move(kept);
                    changed = true;
                }
            }
            above = std::move(printed);
        }
    }
    return changed;
}

} // namespace

void relieve_infill(PrintObject &object)
{
    bool enabled = false;
    for (size_t i = 0; i < object.num_printing_regions(); ++i)
        enabled |= relieved(object.printing_region(i).config());
    const Print *print = object.print();
    if (!enabled || print->config().spiral_mode || print->config().belt_printer)
        return;

    const ThrowIfCanceled canceled = [print]() { if (print->canceled()) throw CanceledException(); };
    const StressConditions conditions(stress_material(print->config(), print->extruders()));
    StressField           field    = compute_stress(make_stress_input(object), conditions, canceled);
    if (field.empty())
        return;
    field.scale(print->config().stress_balance_risk_scale.value / 100.);
    const StressInput     before = make_stress_input(object, CHECK_CELL);
    std::vector<Surfaces> original;
    for (const Layer *layer : object.layers())
        for (const LayerRegion *region : layer->regions())
            original.push_back(region->fill_surfaces.surfaces);
    if (!cut_infill(object, field, canceled))
        return;

    // Whether the gap helps depends on the shape, so calculate it. Very large parts would take too long.
    if (size_t(std::count_if(before.fill.begin(), before.fill.end(), [](float f) { return f > 0.01f; })) > CHECK_CELLS)
        return;
    const double risk = highest_wall_risk(before, before, conditions, canceled),
                 relieved_risk = highest_wall_risk(make_stress_input(object, CHECK_CELL), before, conditions, canceled);
    BOOST_LOG_TRIVIAL(info) << "Stress relieved infill: highest risk of the walls " << risk << " -> " << relieved_risk;
    if (relieved_risk > risk * (1. - WORTH)) {
        size_t i = 0;
        for (Layer *layer : object.layers())
            for (LayerRegion *region : layer->regions())
                region->fill_surfaces.surfaces = std::move(original[i++]);
    }
}

}} // namespace Slic3r::Bluewhale
