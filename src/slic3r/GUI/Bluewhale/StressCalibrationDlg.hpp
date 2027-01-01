#pragma once

#include "slic3r/GUI/GUI_Utils.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"

#include <array>
#include <utility>
#include <vector>

class RadioGroup;
class TextInput;
class wxSizer;
class wxStaticText;

namespace Slic3r { namespace GUI {

class Plater;

// Stress calibration: puts one of the test parts on the plate, and turns what was measured on it into the
// "measured effect" settings of the stress balance. The range is remembered between printing and measuring.
class StressCalibrationDlg : public DPIDialog
{
public:
    StressCalibrationDlg(wxWindow *parent, Plater *plater);

protected:
    void on_dpi_changed(const wxRect &suggested_rect) override;

private:
    struct Range { double fan_first = 0., fan_last = 0., nozzle_low = 0., nozzle_high = 0.; };

    Slic3r::Bluewhale::StressTest test() const;
    bool strips() const { return test() != Slic3r::Bluewhale::StressTest::Bond; }    // has strips
    bool columns() const { return test() != Slic3r::Bluewhale::StressTest::Tension; } // has columns
    bool read_range(Range &range) const;
    void load_range();
    void save_range() const;
    void show_test();
    void update_labels();
    void on_start();
    void on_evaluate();
    // What the balance would choose for an example part with the given effects, compared with the current process
    wxString compare_choice(const std::vector<std::pair<const char *, double>> &effects) const;
    void apply(const std::vector<std::pair<const char *, double>> &effects);

    Plater       *m_plater;
    RadioGroup   *m_kind;
    wxStaticText *m_about, *m_how;
    wxStaticText *m_fan_first_label, *m_fan_last_label, *m_nozzle_low_label, *m_nozzle_high_label;
    TextInput    *m_fan_first, *m_fan_last, *m_nozzle_low, *m_nozzle_high, *m_room;
    wxStaticText *m_room_label;
    wxSizer      *m_strip_sizer, *m_bond_sizer, *m_measure;
    std::array<wxStaticText *, Slic3r::Bluewhale::STRESS_STRIPS>        m_strip_labels;
    std::array<TextInput *, Slic3r::Bluewhale::STRESS_STRIPS>           m_gaps;
    std::array<wxStaticText *, Slic3r::Bluewhale::STRESS_BOND_SEGMENTS> m_bond_labels;
    std::array<std::array<TextInput *, Slic3r::Bluewhale::STRESS_BOND_COLUMNS>, Slic3r::Bluewhale::STRESS_BOND_SEGMENTS> m_grams;
};

}} // namespace Slic3r::GUI
