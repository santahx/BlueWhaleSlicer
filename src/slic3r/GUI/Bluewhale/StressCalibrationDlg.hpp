#pragma once

#include "slic3r/GUI/GUI_Utils.hpp"

#include <vector>

class RadioGroup;
class TextInput;
class wxStaticText;

namespace Slic3r { namespace GUI {

class Plater;

// Stress calibration: puts the break test part on the plate, and turns the measured breaking loads into the
// "measured effect" settings of the stress balance.
class StressCalibrationDlg : public DPIDialog
{
public:
    StressCalibrationDlg(wxWindow *parent, Plater *plater);

protected:
    void on_dpi_changed(const wxRect &suggested_rect) override;

private:
    bool nozzle() const;
    bool read_range(double &start, double &end, double &step);
    void set_defaults();
    void update_labels();
    void on_start();
    void on_evaluate();

    Plater                    *m_plater;
    RadioGroup                *m_kind;
    TextInput                 *m_start, *m_end, *m_step;
    std::vector<wxStaticText*> m_labels;
    std::vector<TextInput*>    m_grams;
};

}} // namespace Slic3r::GUI
