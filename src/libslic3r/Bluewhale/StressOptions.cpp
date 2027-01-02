#include "StressOptions.hpp"

#include "StressCalibration.hpp"

#include "libslic3r/I18N.hpp"

#include <string>
#include <utility>

namespace Slic3r { namespace Bluewhale {

#ifndef L
#define L(s) (s)
#endif

void define_stress_options(const std::function<ConfigOptionDef*(const std::string &key, ConfigOptionType type)> &add)
{
    auto option = [&add](const char *key, ConfigOptionType type, const char *label, const char *tooltip) {
        ConfigOptionDef *def = add(key, type);
        def->label    = label;
        def->category = L("Strength");
        def->tooltip  = tooltip;
        def->mode     = comSimple;
        return def;
    };
    auto percent = [&option](const char *key, const char *label, const char *tooltip, double min, double max, double value) {
        ConfigOptionDef *def = option(key, coPercent, label, tooltip);
        def->sidetext = "%";
        def->min      = min;
        def->max      = max;
        def->set_default_value(new ConfigOptionPercent(value));
    };
    auto degrees = [&option](const char *key, const char *label, const char *tooltip, double min, double max, double value) {
        ConfigOptionDef *def = option(key, coFloat, label, tooltip);
        def->sidetext = u8"\u2103";
        def->min      = min;
        def->max      = max;
        def->set_default_value(new ConfigOptionFloat(value));
    };
    ConfigOptionDef *def;

    def = option("stress_balance", coBool, L("Stress balancing"),
        L("Calculates where the part would pull itself apart along its layer lines while it cools, and chooses fan, nozzle and "
          "bed temperature so that the tension spreads over the whole part. Only what the part needs is changed.\n"
          "Works with every filament; the calculation follows its type. At overhangs and bridges the fan is lowered only half as much and never turned off. "
          "The values come from a simulation; the stress calibration adapts them to your printer."));
    def->set_default_value(new ConfigOptionBool(false));

    def = option("stress_check", coBool, L("Warn of cracks and loose parts"),
        L("Calculates after slicing whether a part can crack between two layers or come loose from the print bed, and says where before you print "
          "or save it. Nothing is changed without you: the message recommends the stress calibration and stress balancing."));
    def->set_default_value(new ConfigOptionBool(false));
    percent("stress_check_limit", L("Limit for loose parts"),
        L("The warning comes when a part pulls at the print bed with more than this share of what the bed holds. That value is an estimate for a clean plate: "
          "lower the limit if parts come loose without a warning, and raise it if warned parts stay on the bed."), 10, 150, 70);

    const char *number_tooltip = L("The number that you read on the measuring stair at this strip of the stress calibration: the first one that you can see in "
                                   "front of the foot. Measure as soon as all feet of all strips are free, and again about an hour later. 0 means not measured. "
                                   "Three numbers of a row set the measured effect of the formula; if both rows are complete, the weaker effect counts. "
                                   "The values belong to the filament that is selected now.");
    for (auto [key, label] : {std::pair{"stress_balance_number_1", L("Strip 1, right after detaching")},
                              std::pair{"stress_balance_number_2", L("Strip 2, right after detaching")},
                              std::pair{"stress_balance_number_3", L("Strip 3, right after detaching")},
                              std::pair{"stress_balance_later_1", L("Strip 1, one hour later")},
                              std::pair{"stress_balance_later_2", L("Strip 2, one hour later")},
                              std::pair{"stress_balance_later_3", L("Strip 3, one hour later")}}) {
        def      = option(key, coInt, label, number_tooltip);
        def->min = 0;
        def->max = STRESS_LAST_NUMBER;
        def->set_default_value(new ConfigOptionInt(0));
    }
    percent("stress_balance_strength", L("Strength of the balancing"),
        L("How much of the calculated change is applied. 100 applies the calculated value, less weakens it and more strengthens it, "
          "up to the limits below."), 0, 200, 100);
    percent("stress_balance_target", L("Target crack risk"),
        L("The tension at the worst place may reach this share of the strength between two layers. A lower value changes more."), 5, 60, 18);
    degrees("stress_balance_room_temperature", L("Room temperature"),
        L("Temperature around the part: of the room, or of the chamber if the printer is enclosed. The colder it is, the stronger the balancing."), 5, 60, 24);
    percent("stress_balance_min_fan", L("Lowest fan speed"),
        L("The part cooling fan is never reduced below this value. Overhangs keep their own fan speed. Plastics that need cooling also have a limit of their own; for PLA it is half the full speed."), 0, 100, 0);
    degrees("stress_balance_max_nozzle", L("Nozzle at most warmer by"),
        L("Layers at risk are printed up to this much hotter so that they weld better. The highest recommended temperature of the "
          "filament is never exceeded. 0 leaves the nozzle temperature unchanged."), 0, 25, 8);
    degrees("stress_balance_max_bed", L("Bed at most warmer by"),
        L("The bed is heated up to this much more after the first layers. 0 leaves the bed temperature unchanged."), 0, 20, 5);
    def = option("stress_balance_aux_fan_off", coBool, L("Turn off auxiliary fan"),
        L("Turns the auxiliary part cooling fan off after the first layers. The calculation assumes still air around the part."));
    def->set_default_value(new ConfigOptionBool(true));
    percent("stress_balance_slowdown", L("Slow down around places at risk"),
        L("Walls within 24 mm of a place at risk are printed up to this much slower, the place itself at normal speed. 0 turns "
          "this off. In the simulation this alone changes little and costs time."), 0, 80, 0);
    percent("stress_balance_corner_flow", L("Extra flow at places at risk"),
        L("Extra material for the walls at places at risk. About 4% welds the layers better; more does not help. Needs relative "
          "extrusion. 0 turns this off."), 0, 10, 0);
    percent("stress_balance_risk_scale", L("Measured crack risk"),
        L("How high the crack risk is on your printer with your filament, compared with the calculated one. Every calculated risk is "
          "multiplied by this, also for the stress relieved infill. The stress calibration leaves this value as it is."), 25, 400, 100);
    percent("stress_balance_nozzle_effect", L("Measured nozzle effect on bonding"),
        L("How strongly a hotter nozzle improves the bond between the layers on your printer, compared with the simulation. "
          "The stress calibration leaves this value as it is."), 0, 400, 100);
    percent("stress_balance_tension_effect", L("Measured effect of the formula"),
        L("How strongly the stress formula lowers the tension on your printer, compared with the simulation. Counts for fan, nozzle and bed "
          "together. The stress calibration determines it."), 0, 400, 100);
    percent("stress_balance_fan_effect", L("Measured fan effect on bonding"),
        L("How strongly the fan weakens the bond between the layers on your printer, compared with the simulation. The stress "
          "calibration leaves this value as it is."), 0, 400, 100);

    def = option("stress_infill", coBool, L("Stress relieved infill"),
        L("Keeps the sparse infill away from walls that are already under high tension, so that it does not pull on them as well. "
          "Works with every infill pattern. Below solid layers the infill closes up to the wall again to support them. The gap is "
          "only made if the calculation shows that it lowers the tension of this part."));
    def->set_default_value(new ConfigOptionBool(false));
    percent("stress_infill_threshold", L("Relieve from crack risk"),
        L("Walls around places above this calculated crack risk get a gap to the infill. A lower value relieves more walls, 0 relieves all of them. Without infill the part carries less."), 0, 100, 18);
    def = option("stress_infill_gap", coFloat, L("Gap to the wall"),
        L("Width of the gap between the wall and the infill. In the "
          "simulation more than 4 mm brings no further gain."));
    def->sidetext = L("mm");
    def->min      = 0;
    def->max      = 20;
    def->set_default_value(new ConfigOptionFloat(4));
    percent("stress_infill_contact", L("Remaining contact"),
        L("Share of these walls that the infill still touches. 0 leaves no infill at the wall, a higher value keeps the wall "
          "stiffer but relieves it less."), 0, 90, 0);
}

}} // namespace Slic3r::Bluewhale
