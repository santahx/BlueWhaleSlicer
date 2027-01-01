#pragma once

namespace Slic3r {
class PrintObject;

namespace Bluewhale {

// Keeps the sparse infill away from walls that the stress model finds overloaded, so that the infill no longer pulls
// on them. Works on the regions to fill, before any pattern is generated, and therefore with every infill pattern.
// Called at the end of PrintObject::prepare_infill().
void relieve_infill(PrintObject &object);

} // namespace Bluewhale
} // namespace Slic3r
