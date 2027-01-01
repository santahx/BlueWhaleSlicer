#pragma once

#include "slic3r/GUI/GUI_Utils.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"

#include <array>
#include <utility>
#include <vector>

class TextInput;

namespace Slic3r { namespace GUI {

class Plater;

// Stress calibration: puts the test part on the plate, and turns what was read from it into the "measured effect" settings of
// the stress balance. What the formula did to the part is remembered between printing and measuring.
class StressCalibrationDlg : public DPIDialog
{
public:
    StressCalibrationDlg(wxWindow *parent, Plater *plater);

protected:
    void on_dpi_changed(const wxRect &suggested_rect) override;

private:
    void on_start();
    void on_evaluate();
    // What the balance would choose for an example part with the given effects, compared with the current process
    wxString compare_choice(const std::vector<std::pair<const char *, double>> &effects) const;
    void apply(const std::vector<std::pair<const char *, double>> &effects);

    Plater    *m_plater;
    TextInput *m_room;
    std::array<TextInput *, Slic3r::Bluewhale::STRESS_STRIPS> m_lift, m_split;
};

}} // namespace Slic3r::GUI
