#pragma once

#include "libslic3r/Color.hpp"

namespace Slic3r { namespace GUI { namespace Bluewhale {

// Colours of what the toolkit draws itself: menus, tooltips, scroll bars, lists.
void apply_native_theme();
// The 3D view is a sea: this is its colour at the top.
ColorRGBA canvas_top();

}}} // namespace Slic3r::GUI::Bluewhale
