#pragma once

#include "libslic3r/Color.hpp"

namespace Slic3r { namespace GUI { namespace Bluewhale {

// Colours of what the toolkit draws itself: menus, tooltips, scroll bars, lists.
void apply_native_theme();
// Colour of the 3D view at the top, kept close to neutral so that it does not tint the filament colours.
ColorRGBA canvas_top();
// Lets GTK lay out a page that was just shown. Opening a file at program start shows the progress window at once,
// and GTK crashes when that window disables text fields that were never laid out.
void settle_layout();
// Switched-off toolbar icon: the drawing stays readable, its colours sink into navy.
void dim_icon_pixel(const unsigned char *rgb, unsigned char *out);

}}} // namespace Slic3r::GUI::Bluewhale
