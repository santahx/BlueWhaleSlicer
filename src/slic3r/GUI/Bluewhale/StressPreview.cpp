#include "StressPreview.hpp"

#include "libslic3r/Bluewhale/StressRisk.hpp"
#include "libvgcode/include/PathVertex.hpp"
#include "libvgcode/include/Types.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Slic3r { namespace Bluewhale {

using libvgcode::EGCodeExtrusionRole;
using libvgcode::PathVertex;

void split_stress_risk(std::vector<PathVertex> &vertices, const std::vector<StressRisk::Piece> &pieces, bool opened)
{
    if (vertices.size() < 2 || pieces.empty())
        return;
    const auto       role_of = [](const StressRisk::Piece &piece) { return piece.at_risk ? EGCodeExtrusionRole::StressRisk : EGCodeExtrusionRole::ExternalPerimeter; };
    const PathVertex move    = vertices.back();
    vertices.pop_back();
    const libvgcode::Vec3 start = vertices.back().position;
    if (opened)
        vertices.back().role = role_of(pieces.front());

    float begin = 0.f;
    for (const StressRisk::Piece &piece : pieces) {
        PathVertex vertex = move;
        vertex.role       = role_of(piece);
        if (vertices.back().role != vertex.role) {
            // A new line type needs a vertex that opens its path, as in libvgcode::convert().
            PathVertex open = vertex;
            open.position   = vertices.back().position;
            open.times.fill(0.f);
            vertices.push_back(open);
        }
        if (&piece != &pieces.back())
            for (size_t i = 0; i < start.size(); ++i)
                vertex.position[i] = start[i] + piece.end * (move.position[i] - start[i]);
        for (float &time : vertex.times)
            time *= piece.end - begin;
        begin = piece.end;
        vertices.push_back(vertex);
    }
}

void share_stress_risk_times(std::vector<PathVertex> &vertices)
{
    const auto wall = [](const PathVertex &v) { return v.role == EGCodeExtrusionRole::ExternalPerimeter || v.role == EGCodeExtrusionRole::StressRisk; };
    const auto length = [&vertices](size_t i) {
        const libvgcode::Vec3 &a = vertices[i - 1].position, &b = vertices[i].position;
        return std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
    };
    for (size_t first = 1, last; first < vertices.size(); first = last) {
        last = first + 1;
        if (!wall(vertices[first]) || !vertices[first].is_extrusion())
            continue;
        bool   mixed = false;
        float  total = length(first);
        auto   times = vertices[first].times;
        for (; last < vertices.size() && vertices[last].gcode_id == vertices[first].gcode_id && wall(vertices[last]) && vertices[last].is_extrusion(); ++last) {
            mixed |= vertices[last].role != vertices[first].role;
            total += length(last);
            for (size_t m = 0; m < times.size(); ++m)
                times[m] += vertices[last].times[m];
        }
        if (!mixed || total <= 0.f)
            continue;
        for (size_t i = first; i < last; ++i)
            for (size_t m = 0; m < times.size(); ++m)
                vertices[i].times[m] = times[m] * length(i) / total;
    }
}

}} // namespace Slic3r::Bluewhale
