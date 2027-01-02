#include "StressModel.hpp"

#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/Surface.hpp"
#include "libslic3r/libslic3r.h"

#include <Eigen/Core>
#include <Eigen/LU>
#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>
#include <tbb/parallel_reduce.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Slic3r { namespace Bluewhale {

namespace {

// See spannung.py; the values of the plastic are in StressMaterial.
constexpr double POISSON      = 0.38;
constexpr double ACTIVATION   = 60e3;   // J/mol
constexpr double GAS          = 8.314;
constexpr double WALL         = 0.9e-3; // m
// The formula in StressBalance was fitted to the later coupled air/spring model, whose risk is this much higher.
constexpr double TO_FORMULA_SCALE = 1.25;

double ambient(double z, const StressConditions &c) { return c.room + 3. + (c.bed - c.room - 3.) * std::exp(-z / 22.); }

using Matrix24 = Eigen::Matrix<double, 24, 24>;
using Vector24 = Eigen::Matrix<double, 24, 1>;

// Unit cube element: stiffness, load of a unit shrinkage, and the row of sigma_zz in the centre.
struct Element
{
    Matrix24 stiffness = Matrix24::Zero();
    Vector24 load      = Vector24::Zero();
    Vector24 stress_zz;
    double   stress_zz_shrink;

    Element()
    {
        using Matrix6 = Eigen::Matrix<double, 6, 6>;
        using Strain  = Eigen::Matrix<double, 6, 24>;
        const double lambda = POISSON / ((1. + POISSON) * (1. - 2. * POISSON)), mu = 1. / (2. * (1. + POISSON));
        Matrix6 d = Matrix6::Zero();
        d.topLeftCorner<3, 3>().setConstant(lambda);
        for (int i = 0; i < 6; ++i)
            d(i, i) += i < 3 ? 2. * mu : mu;
        auto strain = [](double x, double y, double z) {
            Strain b = Strain::Zero();
            for (int i = 0; i < 8; ++i) {
                const double sx = i & 1 ? 1. : -1., sy = i & 2 ? 1. : -1., sz = i & 4 ? 1. : -1.;
                const double a = sx * (1 + sy * y) * (1 + sz * z) / 4., c = sy * (1 + sx * x) * (1 + sz * z) / 4.,
                             e = sz * (1 + sx * x) * (1 + sy * y) / 4.;
                b(0, 3 * i) = b(3, 3 * i + 1) = b(5, 3 * i + 2) = a;
                b(1, 3 * i + 1) = b(3, 3 * i) = b(4, 3 * i + 2) = c;
                b(2, 3 * i + 2) = b(4, 3 * i + 1) = b(5, 3 * i) = e;
            }
            return b;
        };
        Eigen::Matrix<double, 6, 1> shrink;
        shrink << 1, 1, 1, 0, 0, 0;
        const double g = 1. / std::sqrt(3.);
        for (double x : {-g, g})
            for (double y : {-g, g})
                for (double z : {-g, g}) {
                    const Strain b = strain(x, y, z);
                    stiffness += b.transpose() * d * b / 8.;
                    load += b.transpose() * d * shrink / 8.;
                }
        const Strain b = strain(0, 0, 0);
        stress_zz        = (d.row(2) * b).transpose();
        stress_zz_shrink = (d * shrink)(2);
    }
};

// Adds `weight` times the covered share of each cell.
void rasterize(const ExPolygon &poly, double weight, StressInput &in, int z, std::vector<double> &crossings)
{
    constexpr int rows = 12; // scan lines per cell
    const BoundingBox bb = get_extents(poly);
    const double      h  = in.cell;
    const double      dy = h / rows;
    const int r0 = std::max(0, int(std::floor((unscale<double>(bb.min.y()) - in.y0) / dy)));
    const int r1 = std::min(in.size[1] * rows - 1, int(std::floor((unscale<double>(bb.max.y()) - in.y0) / dy)));
    float *layer = in.fill.data() + size_t(z) * in.size[1] * in.size[0];
    for (int r = r0; r <= r1; ++r) {
        const double y = in.y0 + (r + 0.5) * dy;
        crossings.clear();
        auto add = [&crossings, y](const Polygon &p) {
            for (size_t i = 0, j = p.points.size() - 1; i < p.points.size(); j = i++) {
                const double ya = unscale<double>(p.points[j].y()), yb = unscale<double>(p.points[i].y());
                if ((ya <= y) != (yb <= y)) {
                    const double xa = unscale<double>(p.points[j].x()), xb = unscale<double>(p.points[i].x());
                    crossings.push_back(xa + (xb - xa) * (y - ya) / (yb - ya));
                }
            }
        };
        add(poly.contour);
        for (const Polygon &hole : poly.holes)
            add(hole);
        std::sort(crossings.begin(), crossings.end());
        float *row = layer + size_t(r / rows) * in.size[0];
        for (size_t i = 0; i + 1 < crossings.size(); i += 2) {
            const double a = (crossings[i] - in.x0) / h, b = (crossings[i + 1] - in.x0) / h;
            for (int x = std::max(0, int(std::floor(a))); x <= std::min(in.size[0] - 1, int(std::floor(b))); ++x)
                row[x] += float(weight * std::max(0., std::min(b, x + 1.) - std::max(a, double(x))) / rows);
        }
    }
}

} // namespace

std::vector<double> plate_contact(const PrintObject &object, const StressField &field)
{
    const int           nx = field.size[0], ny = field.size[1];
    std::vector<double> out(size_t(nx + 1) * (ny + 1), 0.);
    if (object.layers().empty() || nx == 0)
        return out;
    StressInput in;
    in.size = {nx, ny, 1}, in.cell = field.cell, in.x0 = field.x0, in.y0 = field.y0;
    in.fill.assign(size_t(nx) * ny, 0.f);
    std::vector<double> crossings;
    for (const ExPolygon &island : object.layers().front()->lslices)
        rasterize(island, 1., in, 0, crossings);
    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x)
            for (int i = 0; i < 4; ++i)
                out[size_t(y + (i >> 1)) * (nx + 1) + x + (i & 1)] += 0.25 * in.fill[size_t(y) * nx + x] * in.cell * in.cell;
    return out;
}

std::vector<double> plate_stress(const StressField &field, const std::vector<double> &contact)
{
    // At an edge the pull grows without limit as the cells get smaller. The mean over a spot of fixed size does not, so
    // small strips and large parts can be compared although their cells differ.
    constexpr double    SPOT = 10.; // mm
    const int           nx = field.size[0], ny = field.size[1], reach = int(SPOT / field.cell);
    std::vector<double> out(contact.size(), 0.);
    for (int y = 0; y <= ny; ++y)
        for (int x = 0; x <= nx; ++x) {
            const size_t at = size_t(y) * (nx + 1) + x;
            if (contact[at] <= 0.)
                continue;
            double pull = 0., area = 0.;
            for (int v = std::max(0, y - reach); v <= std::min(ny, y + reach); ++v)
                for (int u = std::max(0, x - reach); u <= std::min(nx, x + reach); ++u)
                    if (const size_t i = size_t(v) * (nx + 1) + u; contact[i] > 0. && std::hypot(u - x, v - y) * field.cell <= SPOT)
                        pull += field.plate_pull[i], area += contact[i];
            out[at] = pull / area;
        }
    return out;
}

namespace {

double average_speed(const ConfigOptionFloatsNullable &speed, double fallback)
{
    const double v = speed.values.empty() ? 0. : speed.get_at(0);
    return std::isfinite(v) && v > 0. ? v : fallback;
}

// Print time of a layer from the covered areas: area / line width = length.
double layer_time(const Layer &layer)
{
    double time = 2.;
    for (const LayerRegion *region : layer.regions()) {
        const PrintRegionConfig &cfg = region->region().config();
        double solid = 0., sparse = 0., total = 0.;
        for (const Surface &s : region->slices.surfaces)
            total += s.area();
        for (const Surface &s : region->fill_surfaces.surfaces)
            if (s.surface_type != stInternalVoid)
                (s.surface_type == stInternal ? sparse : solid) += s.area() * (s.surface_type == stInternal ? s.thickness_layers : 1);
        const double to_mm2 = SCALING_FACTOR * SCALING_FACTOR, line = 0.45;
        const double walls = std::max(0., total - solid - sparse);
        time += to_mm2 / line / 0.8 *
                (walls / average_speed(cfg.inner_wall_speed, 60.) + solid / average_speed(cfg.internal_solid_infill_speed, 100.) +
                 sparse * cfg.sparse_infill_density.value / 100. / average_speed(cfg.sparse_infill_speed, 100.));
    }
    return time;
}

} // namespace

float StressField::sample(double x, double y, double z) const
{
    if (empty())
        return 0.f;
    auto index = [this](double v, int n) { return std::clamp(int(std::floor(v / cell)), 0, n - 1); };
    return at(index(x - x0, size[0]), index(y - y0, size[1]), index(z - 0.05, size[2]));
}

void StressField::scale(double factor)
{
    for (float &r : risk)
        r = float(r * factor);
    for (double &r : layer_risk)
        r *= factor;
    max_risk *= factor;
}

double StressField::layer_risk_at(double z) const
{
    return layer_risk.empty() ? 0. : layer_risk[std::clamp(int(std::floor((z - 0.05) / cell)), 0, int(layer_risk.size()) - 1)];
}

StressInput make_stress_input(const PrintObject &object, double max_cell)
{
    StressInput in;
    BoundingBox bbox;
    for (const Layer *layer : object.layers())
        for (const ExPolygon &e : layer->lslices)
            bbox.merge(get_extents(e.contour));
    if (!bbox.defined || object.layers().empty())
        return in;
    const Vec2d  size(unscale<double>(bbox.size().x()), unscale<double>(bbox.size().y()));
    const double base = object.layers().front()->print_z - object.layers().front()->height;
    const double top  = object.layers().back()->print_z;
    // 6 mm is the cell the model was calibrated with; slim parts need at least a few cells across.
    in.cell = std::min(max_cell, std::clamp(std::min(size.x(), size.y()) / 6., 3., 6.));
    in.x0   = unscale<double>(bbox.min.x()) - 0.25;
    in.y0   = unscale<double>(bbox.min.y()) - 0.25;
    in.size = {int((size.x() + 0.5) / in.cell) + 1, int((size.y() + 0.5) / in.cell) + 1, int((top - base - 0.05) / in.cell) + 1};
    in.fill.assign(size_t(in.size[0]) * in.size[1] * in.size[2], 0.f);

    std::vector<std::vector<const Layer*>> slabs(in.size[2]);
    std::vector<double>                    heights(in.size[2], 0.);
    for (const Layer *layer : object.layers()) {
        const int z = std::clamp(int((layer->print_z - base - 0.05) / in.cell), 0, in.size[2] - 1);
        slabs[z].push_back(layer);
        heights[z] += layer->height;
    }
    tbb::parallel_for(tbb::blocked_range<int>(0, in.size[2]), [&](const tbb::blocked_range<int> &range) {
        std::vector<double> crossings;
        for (int z = range.begin(); z < range.end(); ++z)
            for (const Layer *layer : slabs[z]) {
                const double share = layer->height / in.cell;
                for (const LayerRegion *region : layer->regions()) {
                    const double sparse = region->region().config().sparse_infill_density.value / 100.;
                    for (const Surface &s : region->slices.surfaces)
                        rasterize(s.expolygon, share, in, z, crossings);
                    // The slices count as solid, so take away what the infill leaves empty.
                    for (const ExPolygon &e : region->fill_expolygons)
                        rasterize(e, -share, in, z, crossings);
                    for (const Surface &s : region->fill_surfaces.surfaces)
                        if (s.surface_type != stInternalVoid)
                            rasterize(s.expolygon, s.surface_type == stInternal ? share * sparse * s.thickness_layers : share, in, z, crossings);
                    if (max_cell >= 6. && region->region().config().stress_infill.value)
                        for (const ExPolygon &e : diff_ex(region->fill_expolygons, to_expolygons(region->fill_surfaces.surfaces)))
                            rasterize(e, share * sparse, in, z, crossings);
                }
            }
    });
    for (float &f : in.fill)
        f = std::clamp(f, 0.f, 1.f);

    double copies = double(std::max<size_t>(1, object.instances().size()));
    in.layers.reserve(object.layers().size());
    for (const Layer *layer : object.layers())
        in.layers.push_back({layer->print_z - base, copies * layer_time(*layer)});
    // Other objects on the plate give this one more time to cool.
    if (const Print *print = object.print(); print != nullptr && print->config().print_sequence == PrintSequence::ByLayer)
        for (const PrintObject *other : print->objects())
            if (other != &object && !other->layers().empty()) {
                size_t i = 0;
                for (StressInput::Layer &layer : in.layers) {
                    while (i + 1 < other->layers().size() && other->layers()[i]->print_z < layer.z)
                        ++i;
                    if (other->layers().back()->print_z + 0.01 >= layer.z)
                        layer.time += double(std::max<size_t>(1, other->instances().size())) * layer_time(*other->layers()[i]);
                }
            }
    return in;
}

std::vector<double> weld_quality(const std::vector<StressInput::Layer> &layers, const StressConditions &c)
{
    const size_t n = layers.size();
    std::vector<double> quality(n, 1.), temp(n), dz(n), flux, air, cooling;
    for (size_t i = 0; i < n; ++i)
        dz[i] = std::max(0.02, layers[i].z - (i ? layers[i - 1].z : 0.)) * 1e-3;
    const double reference = std::exp(-ACTIVATION / GAS / (c.material.nozzle + 273.15)) * 0.35,
                 rho_c = c.material.density * c.material.heat, conduction = c.material.conduction;
    for (size_t i = 0; i < n; ++i) {
        temp[i] = c.nozzle - 8.;
        const size_t lo = i > 60 ? i - 60 : 0, m = i + 1 - lo;
        const double *d  = dz.data() + lo;
        double       *u  = temp.data() + lo;
        const double  dmin  = *std::min_element(d, d + m);
        const double  time  = std::max(2., layers[i].time);
        const int     steps = int(time / std::min(0.08, 0.35 * dmin * dmin * rho_c / conduction)) + 1;
        const double  dt    = time / steps;
        const double  h     = 12. + 75. * std::pow(std::clamp(i < 3 ? 0. : c.fan, 0., 1.), 0.7);
        air.resize(m), cooling.resize(m), flux.resize(m);
        for (size_t k = 0; k < m; ++k) {
            air[k] = ambient(layers[lo + k].z, c);
            // The fan reaches mostly the top 5 mm.
            cooling[k] = 12. + (h - 12.) * std::exp(-(layers[i].z - layers[lo + k].z) / 5.);
        }
        double healed = 0.;
        for (int s = 0; s < steps; ++s) {
            std::fill(flux.begin(), flux.end(), 0.);
            for (size_t k = 0; k + 1 < m; ++k) {
                const double f = (u[k + 1] - u[k]) * conduction / rho_c * dt;
                flux[k] += f / (d[k] * d[k]);
                flux[k + 1] -= f / (d[k + 1] * d[k + 1]);
            }
            if (lo == 0)
                flux[0] += (c.bed - u[0]) * 2. * conduction / rho_c * dt / (d[0] * d[0]);
            const double top = cooling[m - 1] / d[m - 1] / rho_c * dt * (u[m - 1] - air[m - 1]);
            for (size_t k = 0; k < m; ++k)
                u[k] += flux[k] - 2. * cooling[k] / WALL / rho_c * dt * (u[k] - air[k]);
            u[m - 1] -= top;
            if (m > 1)
                if (const double seam = (u[m - 1] + u[m - 2]) / 2.; seam > c.material.solid)
                    healed += std::exp(-ACTIVATION / GAS / (seam + 273.15)) * dt;
        }
        if (i > 0)
            quality[i] = std::min(1., std::pow(healed / reference, 0.25));
    }
    return quality;
}

StressField compute_stress(const StressInput &in, const StressConditions &conditions, const ThrowIfCanceled &throw_if_canceled)
{
    static const Element  element;
    const StressMaterial &material = conditions.material;
    StressField out;
    out.size = in.size, out.cell = in.cell, out.x0 = in.x0, out.y0 = in.y0;
    const int nx = in.size[0], ny = in.size[1], nz = in.size[2];
    if (in.fill.empty() || in.layers.empty())
        return out;

    struct Cell { int x, y, z; double fill; std::array<int, 8> node; double stress = 0., peak = 0.; };
    std::vector<Cell>   cells;
    std::vector<size_t> begin(nz + 1, 0); // first cell of each voxel layer
    std::vector<int>    node_id(size_t(nx + 1) * (ny + 1) * (nz + 1), -1);
    std::vector<int>    node_z;
    for (int z = 0; z < nz; ++z) {
        begin[z] = cells.size();
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x)
                if (const float f = in.fill[(size_t(z) * ny + y) * nx + x]; f > 0.03f) {
                    Cell cell{x, y, z, f, {}};
                    for (int i = 0; i < 8; ++i) {
                        int &id = node_id[(size_t(z + (i >> 2)) * (ny + 1) + y + ((i >> 1) & 1)) * (nx + 1) + x + (i & 1)];
                        if (id < 0) {
                            id = int(node_z.size());
                            node_z.push_back(z + (i >> 2));
                        }
                        cell.node[i] = id;
                    }
                    cells.push_back(cell);
                }
    }
    begin[nz] = cells.size();

    const size_t dofs   = node_z.size() * 3;
    const int    window = std::min(28, int(std::ceil(84. / in.cell)));
    std::vector<double> u(dofs), r(dofs), p(dofs), q(dofs), diag(dofs), m(dofs);
    std::vector<double> hold(size_t(nx + 1) * (ny + 1), 0.), step(hold.size());
    out.plate_pull.assign(hold.size(), 0.f);
    std::array<std::vector<size_t>, 8> color;
    for (int layer = 0; layer < nz; ++layer) {
        throw_if_canceled();
        const int bottom = std::max(0, layer - window);
        for (auto &c : color)
            c.clear();
        std::fill(u.begin(), u.end(), 0.);
        std::fill(r.begin(), r.end(), 0.);
        std::fill(diag.begin(), diag.end(), 0.);
        const double shrink = material.expansion * std::max(0., material.solid - ambient((layer + 0.5) * in.cell, conditions)) * material.relaxed;
        auto fixed = [&](int node) { return node_z[node] <= bottom; };
        for (size_t i = begin[bottom]; i < begin[layer + 1]; ++i) {
            const Cell &cell = cells[i];
            color[(cell.x & 1) | (cell.y & 1) << 1 | (cell.z & 1) << 2].push_back(i);
            for (int a = 0; a < 24; ++a)
                if (const int node = cell.node[a / 3]; !fixed(node)) {
                    const size_t dof = size_t(node) * 3 + a % 3;
                    diag[dof] += material.modulus * cell.fill * in.cell * element.stiffness(a, a);
                    if (cell.z == layer)
                        r[dof] -= material.modulus * cell.fill * in.cell * in.cell * shrink * element.load(a);
                }
        }
        // Nodes in the window have consecutive numbers except for the shared bottom plane, so bound the vectors by them.
        size_t lo = dofs, hi = 0;
        for (size_t i = begin[bottom]; i < begin[layer + 1]; ++i)
            for (int node : cells[i].node)
                lo = std::min(lo, size_t(node) * 3), hi = std::max(hi, size_t(node) * 3 + 3);
        if (hi <= lo)
            continue;
        auto apply = [&](const std::vector<double> &v, std::vector<double> &w) {
            std::fill(w.begin() + lo, w.begin() + hi, 0.);
            for (const std::vector<size_t> &c : color)
                tbb::parallel_for(tbb::blocked_range<size_t>(0, c.size(), 256), [&](const tbb::blocked_range<size_t> &range) {
                    for (size_t k = range.begin(); k < range.end(); ++k) {
                        const Cell &cell = cells[c[k]];
                        Vector24    local;
                        for (int a = 0; a < 8; ++a)
                            for (int b = 0; b < 3; ++b)
                                local(3 * a + b) = v[size_t(cell.node[a]) * 3 + b];
                        const Vector24 force = element.stiffness * local * (material.modulus * cell.fill * in.cell);
                        for (int a = 0; a < 8; ++a)
                            if (!fixed(cell.node[a]))
                                for (int b = 0; b < 3; ++b)
                                    w[size_t(cell.node[a]) * 3 + b] += force(3 * a + b);
                    }
                });
        };
        auto dot = [&](const std::vector<double> &a, const std::vector<double> &b) {
            double s = 0.;
            for (size_t i = lo; i < hi; ++i)
                s += a[i] * b[i];
            return s;
        };
        // Conjugate gradients with diagonal preconditioner
        const double goal = dot(r, r) * 1e-6;
        for (size_t i = lo; i < hi; ++i) {
            m[i] = diag[i] > 0. ? 1. / diag[i] : 0.;
            p[i] = m[i] * r[i];
        }
        double rz = 0.;
        for (size_t i = lo; i < hi; ++i)
            rz += r[i] * p[i];
        for (int it = 0; it < 3000 && dot(r, r) > goal; ++it) {
            if (it % 50 == 49)
                throw_if_canceled();
            apply(p, q);
            const double alpha = rz / dot(p, q);
            for (size_t i = lo; i < hi; ++i)
                u[i] += alpha * p[i], r[i] -= alpha * q[i];
            double next = 0.;
            for (size_t i = lo; i < hi; ++i)
                next += r[i] * r[i] * m[i];
            const double beta = next / rz;
            rz = next;
            for (size_t i = lo; i < hi; ++i)
                p[i] = m[i] * r[i] + beta * p[i];
        }
        for (size_t i = begin[bottom]; i < begin[layer + 1]; ++i) {
            Cell  &cell = cells[i];
            double s    = 0.;
            for (int a = 0; a < 24; ++a)
                s += element.stress_zz(a) * u[size_t(cell.node[a / 3]) * 3 + a % 3];
            cell.stress += material.modulus * (s / in.cell + (cell.z == layer ? shrink * element.stress_zz_shrink : 0.));
            cell.peak = std::max(cell.peak, cell.stress);
        }
        if (bottom > 0)
            continue;
        // What the plate has to hold at the nodes that stand on it
        std::fill(step.begin(), step.end(), 0.);
        for (size_t i = begin[0]; i < begin[1]; ++i) {
            const Cell &cell = cells[i];
            Vector24    local;
            for (int a = 0; a < 24; ++a)
                local(a) = u[size_t(cell.node[a / 3]) * 3 + a % 3];
            Vector24 force = element.stiffness * local * (material.modulus * cell.fill * in.cell);
            if (layer == 0)
                force += element.load * (material.modulus * cell.fill * in.cell * in.cell * shrink);
            for (int a = 0; a < 4; ++a)
                step[size_t(cell.y + (a >> 1)) * (nx + 1) + cell.x + (a & 1)] -= force(3 * a + 2);
        }
        for (size_t i = 0; i < hold.size(); ++i) {
            hold[i] += step[i];
            out.plate_pull[i] = std::max(out.plate_pull[i], float(hold[i]));
        }
    }

    const std::vector<double> quality = weld_quality(in.layers, conditions);
    out.risk.assign(in.fill.size(), 0.f);
    out.layer_risk.assign(nz, 0.);
    for (int z = 0; z < nz; ++z) {
        std::vector<double> welds, peaks;
        for (size_t i = 0; i < in.layers.size(); ++i)
            if (in.layers[i].z > 0.3 && in.layers[i].z > z * in.cell + 1e-6 && in.layers[i].z <= (z + 1) * in.cell + 1e-6)
                welds.push_back(quality[i]);
        for (size_t i = begin[z]; i < begin[z + 1]; ++i)
            peaks.push_back(cells[i].peak);
        if (peaks.empty())
            continue;
        double weld = 1.;
        if (!welds.empty()) {
            std::nth_element(welds.begin(), welds.begin() + welds.size() / 2, welds.end());
            weld = std::max(0.05, welds[welds.size() / 2]);
        }
        std::sort(peaks.begin(), peaks.end());
        // 98th percentile, linear between neighbours, to cap single outliers
        const double pos = 0.98 * (peaks.size() - 1);
        const size_t k   = size_t(pos);
        const double cap = peaks[k] + (k + 1 < peaks.size() ? (pos - k) * (peaks[k + 1] - peaks[k]) : 0.);
        const double to_risk = TO_FORMULA_SCALE / (material.weld * weld);
        out.layer_risk[z] = cap * to_risk;
        out.max_risk      = std::max(out.max_risk, out.layer_risk[z]);
        for (size_t i = begin[z]; i < begin[z + 1]; ++i)
            out.risk[(size_t(z) * ny + cells[i].y) * nx + cells[i].x] = float(std::min(cells[i].peak, cap) * to_risk);
    }
    return out;
}

}} // namespace Slic3r::Bluewhale
