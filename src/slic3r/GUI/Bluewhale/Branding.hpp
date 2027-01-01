#pragma once

#include <wx/string.h>

namespace Slic3r { namespace GUI { namespace Bluewhale {

// Puts this program's name into a text that names OrcaSlicer as the running program. Texts about OrcaSlicer itself
// (origin, copyright, licence, its cloud and test models) stay as they are.
wxString brand(const wxString &text);

// Says what this program is derived from, as the AGPL asks of modified versions.
// Translation of a sentence that is about OrcaSlicer, with that name kept.
wxString about_orca(const char *text);
wxString origin_notice();

}}} // namespace Slic3r::GUI::Bluewhale
