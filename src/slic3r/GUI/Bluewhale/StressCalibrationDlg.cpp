#include "StressCalibrationDlg.hpp"

#include "libslic3r/Bluewhale/StressCalibration.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/calib.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/MsgDialog.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/Tab.hpp"
#include "slic3r/GUI/Widgets/Button.hpp"
#include "slic3r/GUI/Widgets/DialogButtons.hpp"
#include "slic3r/GUI/Widgets/Label.hpp"
#include "slic3r/GUI/Widgets/LabeledStaticBox.hpp"
#include "slic3r/GUI/Widgets/RadioGroup.hpp"
#include "slic3r/GUI/Widgets/TextInput.hpp"
#include "slic3r/GUI/format.hpp"

#include <wx/colour.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/valtext.h>

#include <cmath>
#include <cstddef>
#include <string>

namespace Slic3r { namespace GUI {

StressCalibrationDlg::StressCalibrationDlg(wxWindow *parent, Plater *plater)
    : DPIDialog(parent, wxID_ANY, _L("Stress calibration"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE), m_plater(plater)
{
    SetBackgroundColour(*wxWHITE);
    SetForegroundColour(wxColour("#363636"));
    SetFont(Label::Body_14);

    auto      *top   = new wxBoxSizer(wxVERTICAL);
    const int  gap   = FromDIP(10);
    const auto field = FromDIP(wxSize(120, -1));
    const int  wrap  = FromDIP(420);
    auto       input = [this, field](const wxString &unit) {
        auto *out = new TextInput(this, "", unit, "", wxDefaultPosition, field);
        out->GetTextCtrl()->SetValidator(wxTextValidator(wxFILTER_NUMERIC));
        return out;
    };

    // 1. Print
    auto *print = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("1. Print the test part")), wxVERTICAL);
    auto *about = new wxStaticText(this, wxID_ANY, _L("Every segment of the two columns is printed with its own value, starting at the bottom. "
                                                      "Use the filament and the process you want to calibrate."));
    about->Wrap(wrap);
    print->Add(about, 0, wxALL, FromDIP(4));
    m_kind = new RadioGroup(this, {_L("Nozzle temperature"), _L("Fan speed")}, wxHORIZONTAL);
    print->Add(m_kind, 0, wxALL, FromDIP(4));
    auto *grid = new wxFlexGridSizer(2, FromDIP(4), gap);
    auto  row  = [&](const wxString &label, TextInput *&target) {
        grid->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
        target = input("");
        grid->Add(target);
    };
    row(_L("Value of the lowest segment"), m_start);
    row(_L("Value of the highest segment"), m_end);
    row(_L("Step per segment"), m_step);
    print->Add(grid, 0, wxALL, FromDIP(4));
    auto *start = new Button(this, _L("Create test part"));
    start->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    print->Add(start, 0, wxALL | wxALIGN_RIGHT, FromDIP(4));
    top->Add(print, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);

    // 2. Measure
    auto *measure = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("2. Enter the breaking loads")), wxVERTICAL);
    auto *how     = new wxStaticText(this, wxID_ANY, _L("Hold the foot, press a kitchen scale against the nose of the highest segment and note the "
                                                       "highest reading when it breaks. Work downwards, and enter the mean of both columns. Leave "
                                                       "segments empty that were not measured."));
    how->Wrap(wrap);
    measure->Add(how, 0, wxALL, FromDIP(4));
    auto *loads = new wxFlexGridSizer(4, FromDIP(4), gap);
    for (int i = 0; i < Slic3r::Bluewhale::STRESS_TEST_SEGMENTS; ++i) {
        m_labels.push_back(new wxStaticText(this, wxID_ANY, ""));
        m_grams.push_back(input("g"));
        loads->Add(m_labels.back(), 0, wxALIGN_CENTER_VERTICAL);
        loads->Add(m_grams.back());
    }
    measure->Add(loads, 0, wxALL, FromDIP(4));
    auto *evaluate = new Button(this, _L("Evaluate and apply"));
    evaluate->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    measure->Add(evaluate, 0, wxALL | wxALIGN_RIGHT, FromDIP(4));
    top->Add(measure, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);
    top->AddSpacer(gap);

    set_defaults();
    m_kind->Bind(wxEVT_COMMAND_RADIOBOX_SELECTED, [this](wxCommandEvent &) { set_defaults(); });
    for (TextInput *t : {m_start, m_end, m_step})
        t->GetTextCtrl()->Bind(wxEVT_TEXT, [this](wxCommandEvent &e) { update_labels(); e.Skip(); });
    start->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_start(); });
    evaluate->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_evaluate(); });

    wxGetApp().UpdateDlgDarkUI(this);
    SetSizerAndFit(top);
}

bool StressCalibrationDlg::nozzle() const { return m_kind->GetSelection() == 0; }

void StressCalibrationDlg::set_defaults()
{
    // Nozzle: offsets to the temperature of the filament. Fan: percent.
    m_start->GetTextCtrl()->SetValue("0");
    m_end->GetTextCtrl()->SetValue(nozzle() ? "15" : "60");
    m_step->GetTextCtrl()->SetValue(nozzle() ? "3" : "12");
    update_labels();
}

void StressCalibrationDlg::update_labels()
{
    double start = 0., end = 0., step = 0.;
    const bool valid    = read_range(start, end, step);
    const int  segments = valid ? Slic3r::Bluewhale::stress_test_segments(start, end, step) : 0;
    for (int i = 0; i < int(m_labels.size()); ++i) {
        const wxString value = wxString::FromDouble(start + i * step);
        m_labels[i]->SetLabel(i >= segments ? wxString("-") :
                              nozzle()      ? format_wxstr(_L("Segment %1% (+%2% \u2103)"), i + 1, value) :
                                              format_wxstr(_L("Segment %1% (fan %2%%%)"), i + 1, value));
        m_grams[i]->Enable(i < segments);
    }
    Layout();
    Fit();
}

bool StressCalibrationDlg::read_range(double &start, double &end, double &step)
{
    return m_start->GetTextCtrl()->GetValue().ToDouble(&start) && m_end->GetTextCtrl()->GetValue().ToDouble(&end) &&
           m_step->GetTextCtrl()->GetValue().ToDouble(&step) && start >= 0. && step > 0. && end >= start + step &&
           end <= (nozzle() ? 40. : 100.) && (end - start) / step <= Slic3r::Bluewhale::STRESS_TEST_SEGMENTS - 1 + 0.001;
}

void StressCalibrationDlg::on_start()
{
    Calib_Params params;
    if (!read_range(params.start, params.end, params.step)) {
        MessageDialog(this, format_wxstr(_L("Please enter a range with at least two and at most %1% segments."), Slic3r::Bluewhale::STRESS_TEST_SEGMENTS),
                      wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    params.mode       = CalibMode::Calib_Stress;
    params.test_model = nozzle() ? 1 : 0;
    m_plater->calib_stress(params);
    EndModal(wxID_OK);
}

void StressCalibrationDlg::on_evaluate()
{
    double              start = 0., end = 0., step = 0.;
    std::vector<double> grams;
    if (read_range(start, end, step))
        for (int i = 0; i < Slic3r::Bluewhale::stress_test_segments(start, end, step); ++i) {
            double value = 0.;
            m_grams[i]->GetTextCtrl()->GetValue().ToDouble(&value);
            grams.push_back(value);
        }
    const Slic3r::Bluewhale::StressTestResult result = Slic3r::Bluewhale::evaluate_stress_test(nozzle(), start, step, grams);
    if (!result.valid) {
        MessageDialog(this, _L("Please enter the breaking loads of at least two segments."), wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    const int percent = int(std::lround(result.effect * 100.));
    wxString  text    = format_wxstr(_L("Measured effect: %1%%% of the calculated one.\nStrongest segment: %2%.\n"
                                        "Write the effect into the current process?"), percent, wxString::FromDouble(result.best));
    if (result.fit < 0.5)
        text += "\n\n" + _L("The measured values scatter a lot. Better repeat the test before you use the result.");
    MessageDialog ask(this, text, _L("Stress calibration"), wxICON_QUESTION | wxYES_NO);
    if (ask.ShowModal() != wxID_YES)
        return;
    DynamicPrintConfig &config = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    config.set_key_value(nozzle() ? "stress_balance_nozzle_effect" : "stress_balance_fan_effect", new ConfigOptionPercent(percent));
    wxGetApp().get_tab(Preset::TYPE_PRINT)->update_dirty();
    wxGetApp().get_tab(Preset::TYPE_PRINT)->reload_config();
    m_plater->on_config_change(wxGetApp().preset_bundle->full_config());
    EndModal(wxID_OK);
}

void StressCalibrationDlg::on_dpi_changed(const wxRect &)
{
    Fit();
    Refresh();
}

}} // namespace Slic3r::GUI
