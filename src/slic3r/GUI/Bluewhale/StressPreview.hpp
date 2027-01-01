#pragma once

#include "libslic3r/Bluewhale/StressRisk.hpp"
#include "libvgcode/include/PathVertex.hpp"

#include <vector>

namespace Slic3r { namespace Bluewhale {

// BlueWhale: the outer wall at risk as a line type of its own in the preview.

// Divides the last segment of `vertices`, an outer wall move, and gives its pieces their line type.
// `opened`: the vertex in front of it only opens its path.
void split_stress_risk(std::vector<libvgcode::PathVertex> &vertices, const std::vector<StressRisk::Piece> &pieces, bool opened);

// A move keeps its whole time at its last vertex. Where a move has both line types, this hands the time out by length.
void share_stress_risk_times(std::vector<libvgcode::PathVertex> &vertices);

}} // namespace Slic3r::Bluewhale
