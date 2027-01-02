#include "StressWarning.hpp"

#include "StressCalibrationDlg.hpp"

#include "libslic3r/Bluewhale/StressRisk.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "slic3r/GUI/Event.hpp"
#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/MsgDialog.hpp"
#include "slic3r/GUI/PartPlate.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/Tab.hpp"

#include <wx/event.h>

#include <string>

namespace Slic3r { namespace GUI {

bool confirm_stress_warning(Plater *plater, int plate_index)
{
    const Slic3r::Bluewhale::StressRisk *risk = nullptr;
    std::string                          text;
    PartPlateList                       &plates = plater->get_partplate_list();
    for (int i = 0; i < plates.get_plate_count() && text.empty(); ++i)
        if (const GCodeProcessorResult *result = plates.get_plate(i)->get_slice_result(); (plate_index < 0 || i == plate_index) && result && result->stress_risk) {
            risk = result->stress_risk.get();
            text = risk->warning();
        }
    if (text.empty())
        return true;

    const bool    balanced = risk->balanced(), calibrated = risk->calibrated();
    MessageDialog dialog(plater, from_u8(text), _L("Cracks and loose parts"), wxICON_WARNING);
    if (!calibrated)
        dialog.AddButton(wxID_OK, _L("Stress calibration"), true);
    if (!balanced)
        dialog.AddButton(wxID_YES, _L("Turn on stress balancing"), calibrated);
    dialog.AddButton(wxID_NO, _L("Continue anyway"));
    dialog.AddButton(wxID_CANCEL, _L("Cancel"));
    switch (dialog.ShowModal()) {
    case wxID_NO: return true;
    case wxID_OK: {
        StressCalibrationDlg calibration(plater, plater);
        calibration.ShowModal();
        return false;
    }
    case wxID_YES: {
        wxGetApp().preset_bundle->prints.get_edited_preset().config.set_key_value("stress_balance", new ConfigOptionBool(true));
        Tab *tab = wxGetApp().get_tab(Preset::TYPE_PRINT);
        tab->update_dirty();
        tab->reload_config();
        plater->on_config_change(wxGetApp().preset_bundle->full_config());
        // The user sees the new result before anything is printed.
        wxPostEvent(plater, SimpleEvent(EVT_GLTOOLBAR_SLICE_PLATE));
        return false;
    }
    default: return false;
    }
}

}} // namespace Slic3r::GUI
