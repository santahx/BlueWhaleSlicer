#pragma once

#include "libslic3r/Color.hpp"

namespace Slic3r { namespace GUI { namespace Bluewhale {

// Colours of what the toolkit draws itself: menus, tooltips, scroll bars, lists.
void apply_native_theme();
// Colour of the 3D view at the top, kept close to neutral so that it does not tint the filament colours.
ColorRGBA canvas_top();

}}} // namespace Slic3r::GUI::Bluewhale
