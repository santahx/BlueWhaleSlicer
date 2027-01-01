#include "Branding.hpp"

#include "slic3r/GUI/I18N.hpp"
#include "libslic3r_version.h"

#include <wx/string.h>
#include <wx/wxcrt.h>

#include <cstddef>
#include <initializer_list>

namespace Slic3r { namespace GUI { namespace Bluewhale {

namespace {
const wxString NAME = "BlueWhaleSlicer";

bool about_orca_itself(const wxString &text)
{
    for (const char *mark : {"PrusaSlicer", "Pte Ltd", "3D printing community", "OrcaSlicer 2.", "version 2."})
        if (text.Contains(mark))
            return true;
    return false;
}
} // namespace

wxString brand(const wxString &text)
{
    if (!text.Contains("Orca") || about_orca_itself(text))
        return text;
    wxString out;
    for (size_t pos = 0; pos < text.length();) {
        const size_t hit = text.find("Orca", pos);
        if (hit == wxString::npos) {
            out += text.Mid(pos);
            break;
        }
        out += text.Mid(pos, hit - pos);
        size_t end = hit + 4;
        for (const char *tail : {"Slicer", " Slicer", "-Slicer"})
            if (text.Mid(end).StartsWith(tail)) {
                end += wxString(tail).length();
                break;
            }
        // A bare "Orca" is the program only as a word of its own: "Orca Cloud" and "Orca-Badge" are names.
        const bool full_name = end > hit + 4;
        const bool part_of_word = (hit > 0 && (wxIsalnum(text[hit - 1]) || text[hit - 1] == '_' || text[hit - 1] == '/')) ||
                                  (end < text.length() && (wxIsalnum(text[end]) || text[end] == '_' || text[end] == '/'));
        bool keep = part_of_word;
        if (!full_name && !keep && end < text.length()) {
            const wxUniChar next = text[end];
            // Lower case or punctuation after the blank: running text. Capitals: part of a name.
            keep = next == '-' || (next == ' ' && end + 1 < text.length() && wxIsupper(text[end + 1]));
        }
        out += keep ? text.Mid(hit, end - hit) : NAME;
        pos = end;
    }
    return out;
}

wxString about_orca(const char *text) { return (wxGetTranslation)(wxString::FromUTF8(text)); } // the parentheses bypass the macro with brand()

wxString origin_notice()
{
    // TRN %1$s is the version of OrcaSlicer this program is based on
    return wxString::Format(_L("BlueWhaleSlicer is a modified version (since 2027) of %1$s %2$s. It adds stress balancing against cracks between layers. It is free software under the same licence, the GNU Affero General Public License, version 3."),
                            wxString("OrcaSlicer"), wxString(SoftFever_VERSION));
}

}}} // namespace Slic3r::GUI::Bluewhale
