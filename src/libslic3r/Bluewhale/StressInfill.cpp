#include "StressInfill.hpp"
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

// The gap grows with the risk in this many steps and is complete at RAMP above the threshold.
constexpr int    LEVELS = 3;
constexpr double RAMP   = 0.05;

Polygon rectangle(double x0, double y0, double x1, double y1)
{
    return Polygon({Point::new_scale(x0, y0), Point::new_scale(x1, y0), Point::new_scale(x1, y1), Point::new_scale(x0, y1)});
}

// Cells of one voxel layer whose gap reaches at least `level`, grown a little so that neighbours join.
Polygons endangered_cells(const StressField &field, int z, int level, double threshold)
{
    Polygons  out;
    const double limit = threshold + RAMP * (level - 1) / LEVELS, grow = field.cell / 4.;
    for (int y = 0; y < field.size[1]; ++y)
        for (int x = 0; x < field.size[0]; ++x)
            if (field.at(x, y, z) > limit)
                out.push_back(rectangle(field.x0 + x * field.cell - grow, field.y0 + y * field.cell - grow,
                                        field.x0 + (x + 1) * field.cell + grow, field.y0 + (y + 1) * field.cell + grow));
    return union_(out);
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

} // namespace

void relieve_infill(PrintObject &object)
{
    bool enabled = false;
    for (size_t i = 0; i < object.num_printing_regions(); ++i) {
        const PrintRegionConfig &cfg = object.printing_region(i).config();
        enabled |= cfg.stress_infill.value && cfg.stress_infill_gap.value > 0. && cfg.sparse_infill_density.value > 0. &&
                   cfg.sparse_infill_density.value < 100.;
    }
    const Print *print = object.print();
    if (!enabled || print->config().spiral_mode || print->config().belt_printer)
        return;

    const ThrowIfCanceled canceled = [print]() { if (print->canceled()) throw CanceledException(); };
    const StressField     field    = compute_stress(make_stress_input(object), StressConditions(), canceled);
    if (field.empty())
        return;
    BOOST_LOG_TRIVIAL(info) << "Stress relieved infill: highest risk " << field.max_risk;

    const auto  &layers = object.layers();
    BoundingBox  bbox;
    for (const Layer *layer : layers)
        for (const ExPolygon &e : layer->lslices)
            bbox.merge(get_extents(e.contour));
    const double base = layers.front()->print_z - layers.front()->height;

    for (size_t region_id = 0; region_id < object.num_printing_regions(); ++region_id) {
        const PrintRegionConfig &cfg = object.printing_region(region_id).config();
        if (!cfg.stress_infill.value || cfg.stress_infill_gap.value <= 0. || cfg.sparse_infill_density.value <= 0. ||
            cfg.sparse_infill_density.value >= 100.)
            continue;
        const double threshold = cfg.stress_infill_threshold.value / 100.;
        if (field.max_risk <= threshold)
            continue;
        const Polygons stripes = contact_stripes(bbox, cfg.stress_infill_contact.value / 100.);
        std::vector<std::vector<Polygons>> cells(field.size[2], std::vector<Polygons>(LEVELS));
        tbb::parallel_for(tbb::blocked_range<int>(0, field.size[2]), [&](const tbb::blocked_range<int> &range) {
            for (int z = range.begin(); z < range.end(); ++z)
                for (int level = 1; level <= LEVELS; ++level) {
                    cells[z][level - 1] = endangered_cells(field, z, level, threshold);
                    if (!stripes.empty() && !cells[z][level - 1].empty())
                        cells[z][level - 1] = diff(cells[z][level - 1], stripes);
                }
        });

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
                const int   z    = std::clamp(int((layers[i]->print_z - base - 0.05) / field.cell), 0, field.size[2] - 1);
                Polygons    gap;
                for (int level = 1; level <= LEVELS; ++level)
                    if (const Polygons &danger = cells[z][level - 1]; !danger.empty())
                        append(gap, intersection(diff(to_polygons(region->fill_expolygons),
                                                      offset(region->fill_expolygons, -scaled<float>(cfg.stress_infill_gap.value * level / LEVELS))),
                                                 danger));
                gaps[i] = union_ex(gap);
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
                }
            }
            above = std::move(printed);
        }
    }
}

}} // namespace Slic3r::Bluewhale
