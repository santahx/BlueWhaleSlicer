#pragma once

namespace Slic3r { namespace GUI {

class Plater;

// Shows what the check for cracks and loose parts found on the plate (all plates: -1) before it is printed or saved, and offers
// the stress calibration and stress balancing. Returns false if the plate is not to be printed or saved now.
bool confirm_stress_warning(Plater *plater, int plate_index);

}} // namespace Slic3r::GUI
