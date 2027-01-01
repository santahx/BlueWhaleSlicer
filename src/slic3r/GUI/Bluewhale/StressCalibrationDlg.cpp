#include "StressCalibrationDlg.hpp"

#include "libslic3r/AppConfig.hpp"
#include "libslic3r/Bluewhale/StressBalance.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/LocalesUtils.hpp"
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
#include "slic3r/GUI/Widgets/TextInput.hpp"
#include "slic3r/GUI/format.hpp"

#include <wx/colour.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

namespace Slic3r { namespace GUI {

using namespace Slic3r::Bluewhale;

namespace {

constexpr const char *SECTION = "stress_calibration";

// Accepts a comma as well as a point.
bool read(const TextInput *input, double &value)
{
    wxString text = const_cast<TextInput *>(input)->GetTextCtrl()->GetValue();
    text.Replace(",", ".");
    text.Trim().Trim(false);
    return text.ToCDouble(&value) && std::isfinite(value);
}

void write(TextInput *input, double value) { input->GetTextCtrl()->SetValue(wxString::FromDouble(value)); }

} // namespace

StressCalibrationDlg::StressCalibrationDlg(wxWindow *parent, Plater *plater)
    : DPIDialog(parent, wxID_ANY, _L("Stress calibration"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE), m_plater(plater)
{
    SetBackgroundColour(*wxWHITE);
    SetForegroundColour(wxColour("#363636"));
    SetFont(Label::Body_14);

    auto     *top   = new wxBoxSizer(wxVERTICAL);
    const int gap   = FromDIP(10), small = FromDIP(4);
    auto      input = [this](const wxString &unit) { return new TextInput(this, "", unit, "", wxDefaultPosition, FromDIP(wxSize(110, -1))); };
    auto      label = [this](const wxString &text = wxEmptyString) { return new wxStaticText(this, wxID_ANY, text); };
    auto      help  = [this, label](const wxString &text) {
        wxStaticText *out = label(text);
        out->Wrap(FromDIP(560));
        return out;
    };

    // 1. Print
    auto *print = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("1. Print the test part")), wxVERTICAL);
    print->Add(help(_L("Three thin strips, each printed with its own fan speed, show how much the layers pull. The pair of tongues next to each "
                       "strip shows when a layer line cracks. Use the filament and the process you want to calibrate.")), 0, wxALL, small);
    auto *range = new wxFlexGridSizer(4, small, gap);
    range->Add(label(_L("Fan speed of strip 1")), 0, wxALIGN_CENTER_VERTICAL);
    range->Add(m_fan_first = input("%"));
    range->Add(label(_L("Fan speed of strip 3")), 0, wxALIGN_CENTER_VERTICAL);
    range->Add(m_fan_last = input("%"));
    print->Add(range, 0, wxALL, small);
    auto *start = new Button(this, _L("Create test part"));
    start->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    print->Add(start, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(print, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);

    // 2. Measure
    auto *measure = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("2. Enter the measured values")), wxVERTICAL);
    measure->Add(help(_L("Let everything cool down. The number of notches tells the strip: one for strip 1. The wedge is 0.5 mm thick at its tip, "
                         "and there is a mark every 0.5 mm, a wide one at 1, 2 and 3 mm.")), 0, wxALL, small);
    measure->Add(help(_L("Lift: put the strip on a flat table and press down its first two legs. Push the wedge, lying on its side, under the foot "
                         "at the other end until it touches, and read the thickness there.")), 0, wxALL, small);
    measure->Add(help(_L("Crack: stand the wedge on the base between the two tongues and push it in slowly until a tongue cracks. Read the "
                         "thickness where the wedge enters the gap.")), 0, wxALL, small);
    auto *values = new wxFlexGridSizer(3, small, gap);
    values->AddSpacer(0);
    values->Add(label(_L("Lift")));
    values->Add(label(_L_CONTEXT("Crack", "Stress calibration")));
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        values->Add(m_strip_labels[i] = label(), 0, wxALIGN_CENTER_VERTICAL);
        values->Add(m_lift[i] = input(_L("mm")));
        values->Add(m_split[i] = input(_L("mm")));
    }
    values->Add(label(_L("Room temperature")), 0, wxALIGN_CENTER_VERTICAL);
    values->Add(m_room = input(wxString::FromUTF8("\u2103")));
    measure->Add(values, 0, wxALL, small);
    auto *evaluate = new Button(this, _L("Evaluate and apply"));
    evaluate->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    measure->Add(evaluate, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(measure, 0, wxALL | wxEXPAND, gap);

    auto saved = [](const char *key, double fallback) {
        const std::string text = wxGetApp().app_config->get(SECTION, key);
        size_t            read = 0;
        return text.empty() ? fallback : string_to_double_decimal_point(text, &read);
    };
    write(m_fan_first, saved("fan_first", 0.));
    write(m_fan_last, saved("fan_last", 60.));
    write(m_room, wxGetApp().preset_bundle->prints.get_edited_preset().config.opt_float("stress_balance_room_temperature"));
    for (TextInput *t : {m_fan_first, m_fan_last})
        t->GetTextCtrl()->Bind(wxEVT_TEXT, [this](wxCommandEvent &e) { update_labels(); e.Skip(); });
    start->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_start(); });
    evaluate->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_evaluate(); });

    update_labels();
    SetSizerAndFit(top);
    wxGetApp().UpdateDlgDarkUI(this);
}

bool StressCalibrationDlg::read_range(double &first, double &last) const
{
    return read(m_fan_first, first) && read(m_fan_last, last) && first >= 0. && last <= 100. && last >= first + 20.;
}

void StressCalibrationDlg::save_range(double first, double last) const
{
    wxGetApp().app_config->set(SECTION, "fan_first", float_to_string_decimal_point(first));
    wxGetApp().app_config->set(SECTION, "fan_last", float_to_string_decimal_point(last));
}

void StressCalibrationDlg::update_labels()
{
    double     first = 0., last = 0.;
    const bool valid = read_range(first, last);
    for (int i = 0; i < STRESS_STRIPS; ++i)
        m_strip_labels[i]->SetLabel(!valid ? wxString("-") :
            format_wxstr(_L("Strip %1% (fan %2%%%)"), i + 1, wxString::FromDouble(stress_strip_fan(i, first, last), 0)));
    Layout();
}

void StressCalibrationDlg::on_start()
{
    Calib_Params params;
    params.mode = CalibMode::Calib_Stress;
    if (!read_range(params.start, params.end)) {
        // xgettext:no-c-format, no-boost-format
        MessageDialog(this, _L("The two fan speeds have to be at least 20% apart, the lower one first."), wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    save_range(params.start, params.end);
    m_plater->calib_stress(params);
    EndModal(wxID_OK);
}

void StressCalibrationDlg::on_evaluate()
{
    StressReadings readings;
    StressResult   result;
    if (read_range(readings.fan_first, readings.fan_last)) {
        auto value = [](const TextInput *input) { double v = 0.; return read(input, v) ? v : 0.; };
        for (int i = 0; i < STRESS_STRIPS; ++i) {
            readings.lift[i]  = value(m_lift[i]);
            readings.split[i] = value(m_split[i]);
        }
        read(m_room, readings.room);
        readings.nozzle = wxGetApp().preset_bundle->filaments.get_edited_preset().config.opt_int("nozzle_temperature", 0);
        result          = evaluate_stress(readings);
    }
    if (!result.valid) {
        MessageDialog(this, _L("There are not enough values to evaluate. The lift of all three strips and at least one crack have to be measured, and the "
                               "fan speeds have to be the ones that were printed."), wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    wxString text;
    std::vector<std::pair<const char *, double>> effects;
    auto add = [&](const wxString &name, const char *key, const StressEffect &e) {
        // An uncertain value is drawn towards the calculation instead of being refused.
        const double used = weighted_effect(e);
        text += format_wxstr(_L("%1%: measured %2%%% of the calculated value (uncertainty about %3% points), used %4%%%\n"), name,
                             int(std::lround(e.effect * 100.)), int(std::lround(e.error * 100.)), int(std::lround(used * 100.)));
        effects.emplace_back(key, used);
    };
    add(_L("Crack risk"), "stress_balance_risk_scale", result.risk);
    add(_L("Fan on tension"), "stress_balance_tension_effect", result.tension);
    text += "\n" + compare_choice(effects);
    if (result.risk.error > 0.4 * std::max(1., result.risk.effect) || result.tension.error > 0.4)
        text += "\n" + _L("The measured values scatter a lot. Better repeat the test before you use the result.") + "\n";
    text += "\n" + _L("Write the result into the current process?");
    MessageDialog ask(this, text, _L("Stress calibration"), wxICON_QUESTION | wxYES_NO);
    if (ask.ShowModal() == wxID_YES) {
        apply(effects);
        EndModal(wxID_OK);
    }
}

wxString StressCalibrationDlg::compare_choice(const std::vector<std::pair<const char *, double>> &effects) const
{
    constexpr double RISK = 0.3; // calculated, a tall part that is likely to crack
    const DynamicPrintConfig &config = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    auto choose = [&config, RISK](const std::vector<std::pair<const char *, double>> &changed) {
        auto percent = [&](const char *key) {
            for (const auto &[name, value] : changed)
                if (std::string(name) == key)
                    return value;
            return config.option<ConfigOptionPercent>(key)->value / 100.;
        };
        StressLimits l;
        l.target         = percent("stress_balance_target");
        l.room           = config.opt_float("stress_balance_room_temperature");
        l.min_fan        = percent("stress_balance_min_fan");
        l.max_nozzle     = config.opt_float("stress_balance_max_nozzle");
        l.max_bed        = config.opt_float("stress_balance_max_bed");
        l.tension_effect = percent("stress_balance_tension_effect");
        l.fan_effect     = percent("stress_balance_fan_effect");
        l.nozzle_effect  = percent("stress_balance_nozzle_effect");
        return choose_settings(RISK * percent("stress_balance_risk_scale"), 0.3, l);
    };
    auto line = [](const wxString &format, const StressSettings &s) {
        return format_wxstr(format, int(std::lround(s.fan * 100.)), int(std::lround(s.nozzle)), int(std::lround(s.bed))) + "\n";
    };
    return format_wxstr(_L("Example, a part with a calculated crack risk of %1%%% and 30%% fan in the filament:"), int(std::lround(RISK * 100.))) + "\n" +
           line(_L("Formula so far: fan %1%%%, nozzle +%2% \u2103, bed +%3% \u2103"), choose({})) +
           line(_L("Calibrated formula: fan %1%%%, nozzle +%2% \u2103, bed +%3% \u2103"), choose(effects));
}

void StressCalibrationDlg::apply(const std::vector<std::pair<const char *, double>> &effects)
{
    DynamicPrintConfig &config = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    for (const auto &[key, effect] : effects)
        config.set_key_value(key, new ConfigOptionPercent(std::round(effect * 100.)));
    wxGetApp().get_tab(Preset::TYPE_PRINT)->update_dirty();
    wxGetApp().get_tab(Preset::TYPE_PRINT)->reload_config();
    m_plater->on_config_change(wxGetApp().preset_bundle->full_config());
}

void StressCalibrationDlg::on_dpi_changed(const wxRect &)
{
    Fit();
    Refresh();
}

}} // namespace Slic3r::GUI
