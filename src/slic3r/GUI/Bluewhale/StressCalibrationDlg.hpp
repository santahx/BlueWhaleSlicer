#pragma once

#include "slic3r/GUI/GUI_Utils.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"

#include <array>
#include <utility>
#include <vector>

class TextInput;
class wxStaticText;

namespace Slic3r { namespace GUI {

class Plater;

// Stress calibration: puts the test part on the plate, and turns what was read from it into the "measured effect" settings of
// the stress balance. The fan range is remembered between printing and measuring.
class StressCalibrationDlg : public DPIDialog
{
public:
    StressCalibrationDlg(wxWindow *parent, Plater *plater);

protected:
    void on_dpi_changed(const wxRect &suggested_rect) override;

private:
    bool read_range(double &first, double &last) const;
    void save_range(double first, double last) const;
    void update_labels();
    void on_start();
    void on_evaluate();
    // What the balance would choose for an example part with the given effects, compared with the current process
    wxString compare_choice(const std::vector<std::pair<const char *, double>> &effects) const;
    void apply(const std::vector<std::pair<const char *, double>> &effects);

    Plater    *m_plater;
    TextInput *m_fan_first, *m_fan_last, *m_room;
    std::array<wxStaticText *, Slic3r::Bluewhale::STRESS_STRIPS> m_strip_labels;
    std::array<TextInput *, Slic3r::Bluewhale::STRESS_STRIPS>    m_lift, m_split;
};

}} // namespace Slic3r::GUI
