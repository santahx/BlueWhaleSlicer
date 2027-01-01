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
#include "slic3r/GUI/Widgets/RadioGroup.hpp"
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

// Names in the application settings
std::string test_name(StressTest test) { return test == StressTest::Tension ? "strips" : test == StressTest::Bond ? "bond" : "formula"; }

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
    auto      input = [this](const wxString &unit, int width) {
        return new TextInput(this, "", unit, "", wxDefaultPosition, FromDIP(wxSize(width, -1)));
    };
    auto label = [this](const wxString &text = wxEmptyString) { return new wxStaticText(this, wxID_ANY, text); };
    auto row   = [&](wxSizer *grid, wxStaticText *&text, TextInput *&field, const wxString &unit) {
        text  = label();
        field = input(unit, 110);
        grid->Add(text, 0, wxALIGN_CENTER_VERTICAL);
        grid->Add(field);
    };

    // 1. Print
    auto *print = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("1. Print the test part")), wxVERTICAL);
    m_kind = new RadioGroup(this, {_L("Whole formula"), _L("Only the fan (strips)"), _L("Only the layer bond (break test)")}, wxHORIZONTAL);
    print->Add(m_kind, 0, wxALL, small);
    m_about = label();
    print->Add(m_about, 0, wxALL, small);
    auto *range = new wxFlexGridSizer(4, small, gap);
    row(range, m_fan_first_label, m_fan_first, "%");
    row(range, m_fan_last_label, m_fan_last, "%");
    row(range, m_nozzle_low_label, m_nozzle_low, wxString::FromUTF8("\u2103"));
    row(range, m_nozzle_high_label, m_nozzle_high, wxString::FromUTF8("\u2103"));
    print->Add(range, 0, wxALL, small);
    auto *start = new Button(this, _L("Create test part"));
    start->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    print->Add(start, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(print, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);

    // 2. Measure
    m_measure = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("2. Enter the measured values")), wxVERTICAL);
    m_how     = label();
    m_measure->Add(m_how, 0, wxALL, small);

    auto *strips = new wxFlexGridSizer(6, small, gap);
    for (int i = 0; i < STRESS_STRIPS; ++i)
        row(strips, m_strip_labels[i], m_gaps[i], _L("mm"));
    row(strips, m_room_label, m_room, wxString::FromUTF8("\u2103"));
    m_room_label->SetLabel(_L("Room temperature"));
    m_strip_sizer = strips;
    m_measure->Add(strips, 0, wxALL, small);

    auto *bond = new wxFlexGridSizer(1 + STRESS_BOND_COLUMNS, small, gap);
    for (int s = STRESS_BOND_SEGMENTS - 1; s >= 0; --s) { // as the part stands, and in the order of breaking
        bond->Add(m_bond_labels[s] = label(), 0, wxALIGN_CENTER_VERTICAL);
        for (TextInput *&field : m_grams[s])
            bond->Add(field = input("g", 80));
    }
    m_bond_sizer = bond;
    m_measure->Add(bond, 0, wxALL, small);

    auto *evaluate = new Button(this, _L("Evaluate and apply"));
    evaluate->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    m_measure->Add(evaluate, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(m_measure, 0, wxALL | wxEXPAND, gap);
    SetSizer(top);

    write(m_room, wxGetApp().preset_bundle->prints.get_edited_preset().config.opt_float("stress_balance_room_temperature"));
    for (TextInput *t : {m_fan_first, m_fan_last, m_nozzle_low, m_nozzle_high})
        t->GetTextCtrl()->Bind(wxEVT_TEXT, [this](wxCommandEvent &e) { update_labels(); e.Skip(); });
    m_kind->Bind(wxEVT_COMMAND_RADIOBOX_SELECTED, [this](wxCommandEvent &) { show_test(); });
    start->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_start(); });
    evaluate->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_evaluate(); });

    m_kind->SetSelection(wxGetApp().app_config->get(SECTION, "test") == "strips" ? 1 : wxGetApp().app_config->get(SECTION, "test") == "bond" ? 2 : 0);
    show_test();
    wxGetApp().UpdateDlgDarkUI(this);
}

StressTest StressCalibrationDlg::test() const
{
    const int selection = m_kind->GetSelection();
    return selection == 1 ? StressTest::Tension : selection == 2 ? StressTest::Bond : StressTest::Formula;
}

void StressCalibrationDlg::load_range()
{
    Range      range{0., 60., 0., 0.};
    if (columns()) {
        // As far apart as the filament allows: the wider the range, the less the scatter matters.
        const DynamicPrintConfig &filament = wxGetApp().preset_bundle->filaments.get_edited_preset().config;
        const double set  = filament.opt_int("nozzle_temperature", 0);
        const double low  = filament.opt_int("nozzle_temperature_range_low", 0), high = filament.opt_int("nozzle_temperature_range_high", 0);
        range.nozzle_high = high > set ? std::min(10., high - set) : 0.;
        range.nozzle_low  = low > 0. && low < set ? -std::min(20. - range.nozzle_high, set - low) : 0.;
    }
    auto value = [prefix = test_name(test()) + "_"](const char *key, double fallback) {
        const std::string text = wxGetApp().app_config->get(SECTION, prefix + key);
        size_t            read = 0;
        return text.empty() ? fallback : string_to_double_decimal_point(text, &read);
    };
    write(m_fan_first, value("fan_first", range.fan_first));
    write(m_fan_last, value("fan_last", range.fan_last));
    write(m_nozzle_low, value("nozzle_low", range.nozzle_low));
    write(m_nozzle_high, value("nozzle_high", range.nozzle_high));
}

void StressCalibrationDlg::save_range() const
{
    Range range;
    if (!read_range(range))
        return;
    const std::string prefix = test_name(test()) + "_";
    AppConfig        *config = wxGetApp().app_config;
    config->set(SECTION, "test", test_name(test()));
    config->set(SECTION, prefix + "fan_first", float_to_string_decimal_point(range.fan_first));
    config->set(SECTION, prefix + "fan_last", float_to_string_decimal_point(range.fan_last));
    if (columns()) {
        config->set(SECTION, prefix + "nozzle_low", float_to_string_decimal_point(range.nozzle_low));
        config->set(SECTION, prefix + "nozzle_high", float_to_string_decimal_point(range.nozzle_high));
    }
}

void StressCalibrationDlg::show_test()
{
    const StressTest kind = test();
    load_range();
    m_about->SetLabel(kind == StressTest::Formula ?
        _L("One print for everything in the stress formula that can be measured. The five strips bend by the tension inside them, the "
           "four columns behind them show how well the layers hold. Together they give the crack risk on your printer, and how fan and "
           "nozzle change it. Use the filament and the process you want to calibrate.") :
        kind == StressTest::Bond ?
        _L("Four equal columns with four notches each. Fan and nozzle temperature change from segment to segment, so that one print "
           "shows both effects. This is the smaller part of the effect.") :
        _L("Five strips, each printed with its own fan speed. The layers pull together while they cool and bend the strip: the "
           "straightest strip has the least tension. Strip 1 is next to the measuring wedge and has one notch at its end, strip 5 has five."));
    wxString how;
    if (strips())
        how = _L("Let everything cool down and take the strips off without bending them. Lay a strip on a flat table with its legs up. Push "
                 "the wedge under the middle, its flat side on the table, until it touches, and read the thickness at the front edge: "
                 "there is a mark every 0.5 mm, a wide one at 1, 2, 3 and 4 mm.");
    if (columns())
        how += (how.empty() ? wxString() : wxString("\n\n")) +
               _L("Hold the foot, press the nose of the highest segment against a narrow block on a kitchen scale, and note the highest "
                  "reading when it breaks. Work downwards. The order of the columns does not matter. Leave empty what was not measured.");
    m_how->SetLabel(how);
    for (wxStaticText *text : {m_about, m_how}) {
        text->Wrap(-1); // otherwise the same width again does nothing
        text->Wrap(FromDIP(620));
    }
    m_fan_first_label->SetLabel(kind == StressTest::Bond ? _L("Low fan speed") : _L("Fan speed of strip 1"));
    m_fan_last_label->SetLabel(kind == StressTest::Bond ? _L("High fan speed") : _L("Fan speed of strip 5"));
    m_nozzle_low_label->SetLabel(_L("Nozzle, low offset"));
    m_nozzle_high_label->SetLabel(_L("Nozzle, high offset"));
    for (wxWindow *w : std::initializer_list<wxWindow *>{m_nozzle_low_label, m_nozzle_low, m_nozzle_high_label, m_nozzle_high})
        w->Show(columns());
    m_measure->Show(m_strip_sizer, strips(), true);
    m_measure->Show(m_bond_sizer, columns(), true);
    update_labels();
    Layout();
    GetSizer()->SetSizeHints(this);
    Fit();
    Refresh();
}

void StressCalibrationDlg::update_labels()
{
    Range      range;
    const bool valid  = read_range(range);
    auto       number = [](double v) { return wxString::FromDouble(v, 0); };
    for (int i = 0; i < STRESS_STRIPS; ++i)
        m_strip_labels[i]->SetLabel(!valid ? wxString("-") :
            format_wxstr(_L("Strip %1% (fan %2%%%)"), i + 1, number(stress_strip_fan(i, range.fan_first, range.fan_last))));
    for (int s = 0; s < STRESS_BOND_SEGMENTS; ++s) {
        const double nozzle = STRESS_BOND_NOZZLE_HIGH[s] ? range.nozzle_high : range.nozzle_low;
        m_bond_labels[s]->SetLabel(!valid ? wxString("-") :
            format_wxstr(_L("Segment %1% (fan %2%%%, nozzle %3% \u2103)"), s + 1, number(STRESS_BOND_FAN_HIGH[s] ? range.fan_last : range.fan_first),
                         (nozzle > 0. ? wxString("+") : wxString()) + number(nozzle)));
    }
    Layout();
}

bool StressCalibrationDlg::read_range(Range &range) const
{
    if (!read(m_fan_first, range.fan_first) || !read(m_fan_last, range.fan_last) || range.fan_first < 0. || range.fan_last > 100. ||
        range.fan_last < range.fan_first + 20.)
        return false;
    return !columns() ||
           (read(m_nozzle_low, range.nozzle_low) && read(m_nozzle_high, range.nozzle_high) && range.nozzle_low >= -30. &&
            range.nozzle_high <= 30. && range.nozzle_high >= range.nozzle_low + 10.);
}

void StressCalibrationDlg::on_start()
{
    Range range;
    if (!read_range(range)) {
        // xgettext:no-c-format, no-boost-format
        MessageDialog(this, _L("Please enter a range that is wide enough to measure: at least 20% for the fan and 10 \u2103 for the nozzle, the "
                               "lower value first."), wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    if (columns()) {
        const DynamicPrintConfig &filament = wxGetApp().preset_bundle->filaments.get_edited_preset().config;
        const int set = filament.opt_int("nozzle_temperature", 0), high = filament.opt_int("nozzle_temperature_range_high", 0);
        if (high > 0 && set + range.nozzle_high > high) {
            // The slicer would silently print less, and the evaluation would be wrong.
            MessageDialog(this, format_wxstr(_L("The filament may be printed at up to %1% \u2103. Please lower the high offset to %2% \u2103 or less."), high, high - set),
                          wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
            return;
        }
    }
    save_range();
    Calib_Params params;
    params.mode               = CalibMode::Calib_Stress;
    params.test_model         = int(test());
    params.start              = range.fan_first;
    params.end                = range.fan_last;
    params.stress_nozzle_low  = range.nozzle_low;
    params.stress_nozzle_high = range.nozzle_high;
    m_plater->calib_stress(params);
    EndModal(wxID_OK);
}

void StressCalibrationDlg::on_evaluate()
{
    Range      range;
    const bool valid = read_range(range);
    auto       value = [](const TextInput *input) { double v = 0.; return read(input, v) ? v : 0.; };
    std::vector<std::pair<const char *, double>> effects;
    wxString   text;
    bool       uncertain = false;
    auto       add = [&](const wxString &name, const char *key, const StressEffect &e) {
        text += format_wxstr(_L("%1%: %2%%% of the calculated effect, uncertainty about %3% points\n"), name, int(std::lround(e.effect * 100.)),
                             int(std::lround(e.error * 100.)));
        effects.emplace_back(key, e.effect);
        uncertain |= e.error > 0.4;
    };

    std::vector<double> gaps;
    for (const TextInput *input : m_gaps)
        gaps.push_back(value(input));
    std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> grams;
    for (int s = 0; s < STRESS_BOND_SEGMENTS; ++s)
        for (int c = 0; c < STRESS_BOND_COLUMNS; ++c)
            grams[s][c] = value(m_grams[s][c]);
    double room = 24.;
    read(m_room, room);

    if (valid && test() == StressTest::Formula) {
        StressFormulaRange printed{range.fan_first, range.fan_last, range.nozzle_low, range.nozzle_high};
        printed.nozzle = wxGetApp().preset_bundle->filaments.get_edited_preset().config.opt_int("nozzle_temperature", 0);
        printed.room   = room;
        if (const StressFormulaResult r = evaluate_stress_formula(printed, gaps, grams); r.valid) {
            // The values belong together, so that an uncertain one is drawn towards the calculation instead of being refused.
            auto add_weighted = [&](const wxString &name, const char *key, const StressEffect &e) {
                const double used = weighted_effect(e);
                text += format_wxstr(_L("%1%: measured %2%%% of the calculated value (uncertainty about %3% points), used %4%%%\n"), name,
                                     int(std::lround(e.effect * 100.)), int(std::lround(e.error * 100.)), int(std::lround(used * 100.)));
                effects.emplace_back(key, used);
            };
            add_weighted(_L("Crack risk"), "stress_balance_risk_scale", r.risk);
            add_weighted(_L("Fan on tension"), "stress_balance_tension_effect", r.tension);
            add_weighted(_L("Fan on layer bond"), "stress_balance_fan_effect", r.fan);
            add_weighted(_L("Nozzle on layer bond"), "stress_balance_nozzle_effect", r.nozzle);
            text += "\n" + compare_choice(effects);
        }
    } else if (valid && test() == StressTest::Tension) {
        if (const StressEffect e = evaluate_stress_strips(range.fan_first, range.fan_last, room, gaps); e.valid) {
            add(_L("Fan on tension"), "stress_balance_tension_effect", e);
            text += format_wxstr(_L("Without fan, a part has about %1%%% less tension than with 30%% fan.\n"),
                                 int(std::lround(100. * (1. - std::exp(-0.784 * e.effect * std::pow(0.3, 0.7))))));
        }
    } else if (valid) {
        const StressBondResult r = evaluate_stress_bond(range.fan_first, range.fan_last, range.nozzle_low, range.nozzle_high, grams);
        if (r.fan.valid && r.nozzle.valid) {
            add(_L("Fan on layer bond"), "stress_balance_fan_effect", r.fan);
            add(_L("Nozzle on layer bond"), "stress_balance_nozzle_effect", r.nozzle);
        }
    }
    if (effects.empty()) {
        MessageDialog(this, _L("There are not enough values to evaluate. At least three strips, or all four segments of two columns, have to be measured, and "
                               "the range has to be the one that was printed."), wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    if (uncertain)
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
