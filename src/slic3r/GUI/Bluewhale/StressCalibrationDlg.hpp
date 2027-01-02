#pragma once

#include "slic3r/GUI/GUI_Utils.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"
#include "libslic3r/PrintConfig.hpp"

#include <array>
#include <utility>
#include <vector>

class TextInput;

namespace Slic3r { namespace GUI {

class Plater;

// The process with the measured effect that follows from the numbers in it; unchanged while no row of three is complete
DynamicPrintConfig with_stress_numbers(const DynamicPrintConfig &process);

// Stress calibration: puts the test part on the plate, and turns what was read from it into the "measured effect" setting of
// the stress balance.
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
    void apply(const std::vector<std::pair<const char *, double>> &effects, const Slic3r::Bluewhale::StressNumbers &numbers, double room);

    Plater    *m_plater;
    TextInput *m_room;
    std::array<std::array<TextInput *, Slic3r::Bluewhale::STRESS_STRIPS>, Slic3r::Bluewhale::STRESS_ROUNDS> m_number;
};

}} // namespace Slic3r::GUI
