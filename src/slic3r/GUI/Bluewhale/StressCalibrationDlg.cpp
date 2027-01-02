#include "StressCalibrationDlg.hpp"

#include "libslic3r/Bluewhale/StressBalance.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/Utils.hpp"
#include "libslic3r/calib.hpp"
#include "slic3r/GUI/GUI.hpp"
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

#include <wx/bitmap.h>
#include <wx/colour.h>
#include <wx/image.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

namespace Slic3r { namespace GUI {

using namespace Slic3r::Bluewhale;

namespace {

constexpr int PICTURE_WIDTH = 240;

// Accepts a comma as well as a point.
bool read(const TextInput *input, double &value)
{
    wxString text = const_cast<TextInput *>(input)->GetTextCtrl()->GetValue();
    text.Replace(",", ".");
    text.Trim().Trim(false);
    return text.ToCDouble(&value) && std::isfinite(value);
}

double share(const DynamicPrintConfig &config, const char *key) { return config.option<ConfigOptionPercent>(key)->value / 100.; }

StressLimits limits_of(const DynamicPrintConfig &config, const StressMaterial &material)
{
    StressLimits l;
    l.material       = material;
    l.bed            = material.bed;
    l.target         = share(config, "stress_balance_target");
    l.room           = config.opt_float("stress_balance_room_temperature");
    l.min_fan        = std::max(share(config, "stress_balance_min_fan"), material.min_fan);
    l.max_nozzle     = config.opt_float("stress_balance_max_nozzle");
    l.max_bed        = config.opt_float("stress_balance_max_bed");
    l.tension_effect = share(config, "stress_balance_tension_effect");
    l.fan_effect     = share(config, "stress_balance_fan_effect");
    l.nozzle_effect  = share(config, "stress_balance_nozzle_effect");
    return l;
}

StressMaterial edited_material()
{
    const auto *type = wxGetApp().preset_bundle->filaments.get_edited_preset().config.option<ConfigOptionStrings>("filament_type");
    return stress_material(type && !type->empty() ? type->get_at(0) : std::string());
}

const std::array<std::array<const char *, STRESS_STRIPS>, STRESS_ROUNDS> NUMBER_KEYS{
    {{"stress_balance_number_1", "stress_balance_number_2", "stress_balance_number_3"},
     {"stress_balance_later_1", "stress_balance_later_2", "stress_balance_later_3"}}};

void write(TextInput *input, double value) { input->GetTextCtrl()->SetValue(wxString::FromDouble(value)); }

} // namespace

DynamicPrintConfig with_stress_numbers(const DynamicPrintConfig &process)
{
    DynamicPrintConfig out = process;
    StressNumbers      numbers{};
    bool               entered = false;
    for (int round = 0; round < STRESS_ROUNDS; ++round)
        for (int i = 0; i < STRESS_STRIPS; ++i) {
            numbers[round][i] = process.opt_int(NUMBER_KEYS[round][i]);
            entered |= numbers[round][i] > 0;
        }
    // Without any number the calculated value counts again.
    if (const StressRounds result = evaluate_stress_rounds(numbers, process.opt_float("stress_balance_room_temperature"), edited_material()); result.valid() || !entered)
        out.set_key_value("stress_balance_tension_effect", new ConfigOptionPercent(std::round(100. * result.effect)));
    return out;
}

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
        out->Wrap(FromDIP(4 * PICTURE_WIDTH));
        return out;
    };

    // 1. Print
    auto *print = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("1. Print the test strips")), wxVERTICAL);
    print->Add(help(_L("The tension in the plastic bends each of the three strips upwards. Strip 1 is printed without the formula of stress balancing, "
                       "strip 2 with half and strip 3 with its full strength. If the formula works, strip 3 bends the least. The strips are printed one after the "
                       "other. Use the filament and the process you want to calibrate. The measuring stair is printed together with strip 1. You can also print it alone if you lost it.")), 0, wxALL, small);
    auto *buttons = new wxBoxSizer(wxHORIZONTAL);
    auto *stair   = new Button(this, _L("Create only the measuring stair"));
    stair->SetStyle(ButtonStyle::Regular, ButtonType::Choice);
    buttons->Add(stair, 0, wxRIGHT, gap);
    auto *start = new Button(this, _L("Create test strips"));
    start->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    buttons->Add(start);
    print->Add(buttons, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(print, 0, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, gap);

    // 2. Measure
    auto *measure = new wxStaticBoxSizer(new LabeledStaticBox(this, _L("2. Measure with the stair")), wxVERTICAL);
    const std::array<wxString, 4> steps{
        _L("Let everything cool down completely on the print bed. Only then bend the plate until all feet of all three strips are free, even if one came loose earlier."),
        _L("Lay the plate down flat. Push the stair, its low end first, under the last foot of strip 1 until it stops. If a grip came loose too, tape it down."),
        _L("Read the first number that you can see in front of the foot. If the whole stair fits under it, enter 19. Do the same with strips 2 and 3."),
        _L("Measure all three strips again after an hour or the next morning. This shows how much a finished part still warps while it cools.")};
    auto *pictures = new wxFlexGridSizer(int(steps.size()), small, gap);
    for (size_t i = 0; i < steps.size(); ++i) {
        // Drawn by bluewhale/modell/anleitung.py
        wxImage image;
        if (image.LoadFile(from_u8(Slic3r::resources_dir() + "/calib/stress_balance/schritt_" + std::to_string(i + 1) + ".png"), wxBITMAP_TYPE_PNG))
            image.Rescale(FromDIP(PICTURE_WIDTH), FromDIP(PICTURE_WIDTH) * 3 / 4, wxIMAGE_QUALITY_HIGH);
        pictures->Add(new wxStaticBitmap(this, wxID_ANY, image.IsOk() ? wxBitmap(image) : wxBitmap()));
    }
    for (size_t i = 0; i < steps.size(); ++i) {
        wxStaticText *text = label(wxString::Format("%d. ", int(i + 1)) + steps[i]);
        text->Wrap(FromDIP(PICTURE_WIDTH));
        pictures->Add(text);
    }
    measure->Add(pictures, 0, wxALL, small);
    auto *values = new wxFlexGridSizer(1 + STRESS_STRIPS, small, gap);
    values->AddSpacer(0);
    const std::array<wxString, STRESS_STRIPS> names{_L("Strip 1 (without formula)"), _L("Strip 2 (half strength)"), _L("Strip 3 (full strength)")};
    for (const wxString &name : names)
        values->Add(label(name));
    const std::array<wxString, STRESS_ROUNDS> rounds{_L("Right after detaching"), _L("One hour later")};
    for (int round = 0; round < STRESS_ROUNDS; ++round) {
        values->Add(label(rounds[round]), 0, wxALIGN_CENTER_VERTICAL);
        for (TextInput *&number : m_number[round])
            values->Add(number = input(_L_CONTEXT("Number", "Stress calibration")));
    }
    values->Add(label(_L("Room temperature")), 0, wxALIGN_CENTER_VERTICAL);
    values->Add(m_room = input(wxString::FromUTF8("\u2103")));
    measure->Add(values, 0, wxALL, small);
    auto *evaluate = new Button(this, _L("Evaluate and apply"));
    evaluate->SetStyle(ButtonStyle::Confirm, ButtonType::Choice);
    measure->Add(evaluate, 0, wxALL | wxALIGN_RIGHT, small);
    top->Add(measure, 0, wxALL | wxEXPAND, gap);

    const DynamicPrintConfig &process = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    write(m_room, process.opt_float("stress_balance_room_temperature"));
    for (int round = 0; round < STRESS_ROUNDS; ++round)
        for (int i = 0; i < STRESS_STRIPS; ++i)
            if (const int number = process.opt_int(NUMBER_KEYS[round][i]); number > 0)
                write(m_number[round][i], number);
    stair->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        m_plater->calib_stress({}, true);
        EndModal(wxID_OK);
    });
    start->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_start(); });
    evaluate->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { on_evaluate(); });

    SetSizerAndFit(top);
    wxGetApp().UpdateDlgDarkUI(this);
}

void StressCalibrationDlg::on_start()
{
    PresetBundle      &presets = *wxGetApp().preset_bundle;
    const BedType      plate   = presets.project_config.opt_enum<BedType>("curr_bed_type");
    const std::array<std::string, 2> keys{get_bed_temp_1st_layer_key(plate), get_bed_temp_key(plate)};
    // The calculated values belong to the usual bed of the material. Few printers heat further than this.
    constexpr int BED_TOLERANCE = 5, BED_LIMIT = 110;
    const int     wanted     = int(std::lround(edited_material().bed));
    bool          change_bed = false;
    if (const auto *bed = presets.filaments.get_edited_preset().config.option<ConfigOptionInts>(keys.back()); bed && wanted <= BED_LIMIT && std::abs(bed->get_at(0) - wanted) > BED_TOLERANCE) {
        MessageDialog ask(this, format_wxstr(_L("The filament heats the bed to %1% \u2103, but the evaluation is calculated for %2% \u2103. Use %2% \u2103 for "
                                                "this print? The saved filament stays as it is."), bed->get_at(0), wanted),
                          _L("Stress calibration"), wxICON_QUESTION | wxYES_NO);
        change_bed = ask.ShowModal() == wxID_YES;
    }
    Calib_Params params;
    params.mode  = CalibMode::Calib_Stress;
    params.start = STRESS_FAN_FIRST;
    params.end   = STRESS_FAN_LAST;
    m_plater->calib_stress(params);
    if (change_bed) {
        DynamicPrintConfig &filament = presets.filaments.get_edited_preset().config;
        for (const std::string &key : keys)
            if (auto *bed = filament.option<ConfigOptionInts>(key))
                std::fill(bed->values.begin(), bed->values.end(), wanted);
        wxGetApp().get_tab(Preset::TYPE_FILAMENT)->update_dirty();
        wxGetApp().get_tab(Preset::TYPE_FILAMENT)->reload_config();
        m_plater->on_config_change(presets.full_config());
    }
    EndModal(wxID_OK);
}

void StressCalibrationDlg::on_evaluate()
{
    StressNumbers numbers{};
    bool          complete = true;
    for (int round = 0; round < STRESS_ROUNDS; ++round) {
        int filled = 0;
        for (int i = 0; i < STRESS_STRIPS; ++i) {
            if (m_number[round][i]->GetTextCtrl()->GetValue().Trim().empty())
                continue;
            ++filled;
            if (double number = 0.; read(m_number[round][i], number) && number == std::floor(number) && number >= 1. && number <= STRESS_LAST_NUMBER)
                numbers[round][i] = int(number);
            else
                complete = false;
        }
        complete &= filled == 0 || filled == STRESS_STRIPS;
    }
    double room = StressReadings().room;
    read(m_room, room);
    const StressRounds rounds = evaluate_stress_rounds(numbers, room, edited_material());
    if (!complete || !rounds.valid()) {
        MessageDialog(this, format_wxstr(_L("Enter the number you read for all three strips of a row, whole numbers from 1 to %1%. Leave a row empty if you have not measured it yet."), STRESS_LAST_NUMBER),
                      wxEmptyString, wxICON_WARNING | wxOK).ShowModal();
        return;
    }
    const StressResult &result = rounds.round[rounds.used];
    wxString text = result.verdict == StressVerdict::Works    ? _L("The formula works: strip 3 bends clearly less than strip 1.") :
                    result.verdict == StressVerdict::NoEffect ? _L("No effect of the formula can be seen: strips 1 and 3 bend about the same.") :
                                                                _L("Unclear: strips 1 and 3 differ only a little. Better measure again before you use the result.");
    text += "\n";
    if (result.uneven)
        text += _L("Strip 2 does not fit to the other two. Better measure all three again.") + "\n";
    if (result.coarse)
        text += _L("The strips of this plastic bend too little or too much for the stair to show the difference exactly. The measurement therefore counts less.") + "\n";
    if (std::all_of(rounds.round.begin(), rounds.round.end(), [](const StressResult &round) { return round.valid; })) {
        auto rise = [&numbers](int strip) {
            const double mm = stress_step_height(stress_step_of_number(numbers[1][strip])) - stress_step_height(stress_step_of_number(numbers[0][strip]));
            return wxString::Format("%+.1f", mm);
        };
        text += (rounds.used == 0 ? _L("The first measurement shows the weaker effect, so it sets the formula.") :
                                    _L("The second measurement shows the weaker effect, so it sets the formula.")) + "\n";
        text += format_wxstr(_L("Warping while the finished part went on cooling: strip 1 %1% mm, strip 2 %2% mm, strip 3 %3% mm."), rise(0), rise(1), rise(2)) + "\n";
    }
    // An uncertain value is drawn towards the calculation instead of being refused.
    const double used = rounds.effect;
    const std::vector<std::pair<const char *, double>> effects{{"stress_balance_tension_effect", used}};
    text += "\n" + format_wxstr(_L("%1%: measured %2%%% of the calculated value (uncertainty about %3% points), used %4%%%\n"), _L("Effect of the formula"),
                                int(std::lround(result.tension.effect * 100.)), int(std::lround(result.tension.error * 100.)), int(std::lround(used * 100.)));
    text += "\n" + compare_choice(effects);
    text += "\n" + _L("Write the calibrated formula into the current process? It belongs to this material, so save a process of its own for each material.");
    MessageDialog ask(this, text, _L("Stress calibration"), wxICON_QUESTION | wxYES_NO);
    if (ask.ShowModal() == wxID_YES) {
        apply(effects, numbers, room);
        EndModal(wxID_OK);
    }
}

wxString StressCalibrationDlg::compare_choice(const std::vector<std::pair<const char *, double>> &effects) const
{
    constexpr double RISK = 0.3; // calculated, a tall part that is likely to crack
    const DynamicPrintConfig &config   = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    const auto               *speed    = wxGetApp().preset_bundle->filaments.get_edited_preset().config.option<ConfigOptionFloats>("fan_max_speed");
    const StressMaterial      material = edited_material();
    const double              fan      = speed && !speed->empty() ? std::clamp(speed->get_at(0) / 100., 0., 1.) : 0.3;
    StressLimits              usual    = limits_of(config, material);
    usual.room = 24.;
    const double reference = RISK / stress_factor({fan, 0., 0.}, usual);
    auto choose = [&](const std::vector<std::pair<const char *, double>> &changed) {
        DynamicPrintConfig used = config;
        for (const auto &[key, value] : changed)
            used.set_key_value(key, new ConfigOptionPercent(100. * value));
        return choose_settings(reference * share(used, "stress_balance_risk_scale"), fan, limits_of(used, material));
    };
    auto line = [](const wxString &format, const StressSettings &s) {
        return format_wxstr(format, int(std::lround(s.fan * 100.)), int(std::lround(s.nozzle)), int(std::lround(s.bed))) + "\n";
    };
    return format_wxstr(_L("Example, a part with a calculated crack risk of %1%%% and %2%%% fan in the filament:"), int(std::lround(RISK * 100.)),
                        int(std::lround(fan * 100.))) + "\n" +
           line(_L("Formula so far: fan %1%%%, nozzle +%2% \u2103, bed +%3% \u2103"), choose({})) +
           line(_L("Calibrated formula: fan %1%%%, nozzle +%2% \u2103, bed +%3% \u2103"), choose(effects));
}

void StressCalibrationDlg::apply(const std::vector<std::pair<const char *, double>> &effects, const StressNumbers &numbers, double room)
{
    DynamicPrintConfig &config = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    for (const auto &[key, effect] : effects)
        config.set_key_value(key, new ConfigOptionPercent(std::round(effect * 100.)));
    for (int round = 0; round < STRESS_ROUNDS; ++round)
        for (int i = 0; i < STRESS_STRIPS; ++i)
            config.set_key_value(NUMBER_KEYS[round][i], new ConfigOptionInt(numbers[round][i]));
    config.set_key_value("stress_balance_room_temperature", new ConfigOptionFloat(room));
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
