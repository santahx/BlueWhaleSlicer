#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/Bluewhale/StressBalance.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"
#include "libslic3r/Bluewhale/StressMaterial.hpp"
#include "libslic3r/Bluewhale/StressModel.hpp"
#include "libslic3r/Bluewhale/StressRisk.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/GCodeReader.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/Surface.hpp"
#include "libslic3r/calib.hpp"

#include "test_helpers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Slic3r;
using namespace Slic3r::Bluewhale;
using namespace Slic3r::Test;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

// A tall PETG box that the model finds at risk, with settings that print it with plenty of fan.
DynamicPrintConfig petg(std::initializer_list<ConfigBase::SetDeserializeItem> extra = {})
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_deserialize_strict({{"filament_type", "PETG"}, {"nozzle_temperature", "240"}, {"nozzle_temperature_initial_layer", "240"},
        {"nozzle_temperature_range_high", "260"}, {"hot_plate_temp", "80"}, {"hot_plate_temp_initial_layer", "80"}, {"curr_bed_type", "High Temp Plate"},
        {"fan_min_speed", "30"}, {"fan_max_speed", "30"}, {"close_fan_the_first_x_layers", "3"}, {"layer_height", "0.3"},
        {"initial_layer_print_height", "0.3"}, {"wall_loops", "3"}, {"sparse_infill_density", "15%"}, {"skirt_loops", "0"},
        {"stress_balance_target", "10%"}, {"stress_infill_threshold", "10%"}, {"use_relative_e_distances", "1"},
        {"layer_change_gcode", "G92 E0"}, {"gcode_comments", "0"}});
    config.set_deserialize_strict(extra);
    return config;
}

TriangleMesh box() { return make_cube(50, 50, 50); }

double sparse_area(const Print &print, double z)
{
    double area = 0.;
    for (const Layer *layer : print.objects().front()->layers())
        if (std::abs(layer->print_z - z) < 0.16)
            for (const LayerRegion *region : layer->regions())
                for (const Surface &s : region->fill_surfaces.surfaces)
                    if (s.surface_type == stInternal)
                        area = std::max(area, s.area() * SCALING_FACTOR * SCALING_FACTOR);
    return area;
}

} // namespace

TEST_CASE("The stress model gives the values of the Python reference", "[StressBalance]")
{
    // Box of 10 cells with 15 % infill, 0.2 mm layers of 40 s; reference: spannung.py
    StressInput in;
    in.size = {10, 10, 10};
    in.cell = 6.;
    for (int z = 0; z < 10; ++z)
        for (int y = 0; y < 10; ++y)
            for (int x = 0; x < 10; ++x)
                in.fill.push_back(z == 0 ? 1.f : (x == 0 || y == 0 || x == 9 || y == 9) ? 0.65f : 0.15f);
    for (int i = 0; i < 300; ++i)
        in.layers.push_back({(i + 1) * 0.2, 40.});
    const StressField field = compute_stress(in, StressConditions(), []() {});
    const std::array<double, 8> reference{0.1674, 0.2488, 0.2538, 0.2584, 0.2533, 0.2329, 0.1956, 0.1386};
    for (size_t z = 0; z < reference.size(); ++z) {
        INFO("cell layer " << z);
        CHECK_THAT(field.layer_risk[z], WithinRel(reference[z], 0.02));
    }
}

TEST_CASE("The balance takes the smallest change that reaches the target", "[StressBalance]")
{
    StressLimits limits;
    SECTION("nothing to do") {
        const StressSettings s = choose_settings(0.1, 0.3, limits);
        CHECK_THAT(s.fan, WithinAbs(0.3, 1e-6));
        CHECK_THAT(s.nozzle, WithinAbs(0., 1e-6));
        CHECK_THAT(s.bed, WithinAbs(0., 1e-6));
    }
    SECTION("typical tall part at 24 degrees") {
        const StressSettings s = choose_settings(0.30, 0.3, limits);
        CHECK_THAT(s.fan, WithinAbs(0., 1e-6));
        CHECK(0.30 * stress_factor(s, limits) <= limits.target);
    }
    SECTION("unreachable target uses all limits") {
        const StressSettings s = choose_settings(0.9, 0.3, limits);
        CHECK_THAT(s.fan, WithinAbs(limits.min_fan, 1e-6));
        CHECK_THAT(s.nozzle, WithinAbs(limits.max_nozzle, 1e-6));
        CHECK_THAT(s.bed, WithinAbs(limits.max_bed, 1e-6));
    }
    SECTION("a part without risk keeps its settings") {
        const StressSettings s = choose_settings(0.05, 0.8, limits);
        CHECK_THAT(s.fan, WithinAbs(0.8, 1e-6));
        CHECK(s.nozzle == 0.);
        CHECK(s.bed == 0.);
    }
    SECTION("the fan is never raised above the preset") {
        CHECK(choose_settings(0.3, 0.1, limits).fan <= 0.1);
    }
}

// The fan speeds, 0..255, at which bridges above the first layers are printed
std::vector<double> bridge_fans(const std::string &gcode)
{
    std::vector<double> out;
    std::istringstream  in(gcode);
    double              fan    = 0.;
    bool                bridge = false;
    for (std::string line; std::getline(in, line);) {
        if (line.rfind(";TYPE:", 0) == 0)
            bridge = line == ";TYPE:Bridge" || line == ";TYPE:Internal Bridge";
        else if (line.rfind("M106 S", 0) == 0)
            fan = std::stod(line.substr(6));
        else if (line.rfind("M107", 0) == 0)
            fan = 0.;
        else if (bridge && line.rfind("G1 X", 0) == 0 && line.find(" E") != std::string::npos && line.find(" E-") == std::string::npos)
            out.push_back(fan);
    }
    return out;
}

TEST_CASE("The stress balance lowers the fan at bridges half as much as elsewhere", "[StressBalance]")
{
    // Elsewhere the fan of this box goes from 30 % to off.
    const std::vector<double> fans = bridge_fans(slice({box()}, petg({{"stress_balance", "1"}, {"enable_overhang_bridge_fan", "1"}, {"overhang_fan_speed", "80"}})));
    REQUIRE_FALSE(fans.empty());
    CHECK(std::all_of(fans.begin(), fans.end(), [](double fan) { return std::abs(fan - 102.) < 1.5; }));
}

TEST_CASE("The stress balance changes fan and temperatures only when it is on", "[StressBalance]")
{
    const std::string off = slice({box()}, petg());
    CHECK(off.find("stress balance") == std::string::npos);

    const std::string on = slice({box()}, petg({{"stress_balance", "1"}}));
    REQUIRE(on.find("; stress balance: risk") != std::string::npos);
    std::set<int> nozzle;
    double        fan_high = 0., z = 0., length = 0., length_off = 0.;
    GCodeReader   reader;
    reader.parse_buffer(on, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        z = self.z();
        if (line.cmd_is("M104") || line.cmd_is("M109")) {
            float s = 0.f;
            if (line.has_value('S', s) && s > 150)
                nozzle.insert(int(s));
        } else if (line.cmd_is("M106") && line.raw().find("P2") == std::string::npos) {
            float s = 0.f;
            line.has_value('S', s);
            if (z > 1. && z < 40.)
                fan_high = std::max<double>(fan_high, s);
        } else if (line.extruding(self))
            length += line.dist_XY(self);
    });
    reader = GCodeReader();
    reader.parse_buffer(off, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        if (line.extruding(self))
            length_off += line.dist_XY(self);
    });
    CHECK(fan_high <= 1.);
    CHECK(*nozzle.rbegin() > 240);
    CHECK(*nozzle.rbegin() <= 248);
    // The path itself stays the same.
    CHECK_THAT(length, WithinRel(length_off, 1e-6));
}

TEST_CASE("The type of the filament decides the material", "[StressBalance]")
{
    const StressMaterial petg = stress_material("PETG"), defaults;
    CHECK(petg.fitted);
    // The defaults of the structure and the row of the table are the same plastic.
    CHECK(petg.solid == defaults.solid);
    CHECK(petg.severity() == defaults.severity());
    CHECK(petg.fan_tension == defaults.fan_tension);
    CHECK(petg.lift == defaults.lift);
    CHECK(petg.lift_room == defaults.lift_room);

    CHECK(stress_material("PE").solid != petg.solid);
    CHECK(stress_material("PCTG").solid == petg.solid);
    CHECK(stress_material("Silk PLA+").solid == stress_material("PLA").solid);
    CHECK(stress_material("pa6-cf").solid == stress_material("PA").solid);
    CHECK(stress_material("PA6-CF").expansion < stress_material("PA").expansion);
    CHECK(stress_material("PPSU").solid == stress_material("PEI-1010").solid);
    CHECK(stress_material("PC-ABS").solid == stress_material("PC").solid);
    const StressMaterial unknown = stress_material("something new");
    CHECK(unknown.solid == petg.solid);
    CHECK_FALSE(unknown.fitted);

    // ABS cracks more easily than PLA.
    CHECK(stress_material("ABS").severity() > 1.5 * stress_material("PLA").severity());
}

TEST_CASE("The formula works in the right direction for every material", "[StressBalance]")
{
    const std::string type = GENERATE("PLA", "PETG", "PETG-CF", "ABS", "ASA", "HIPS", "PC", "PA6", "PAHT-CF", "PP", "PE", "POM", "TPU", "PEI-9085", "PEEK", "PPS-CF");
    CAPTURE(type);
    StressLimits l;
    l.material = stress_material(type);
    l.bed      = l.material.bed;
    const double normal = stress_factor({0.3, 0., 0.}, l);
    CHECK_THAT(normal, WithinRel(0.981, 0.001)); // the reference conditions
    CHECK(stress_factor({1., 0., 0.}, l) > normal);
    CHECK(stress_factor({0., 0., 0.}, l) < normal);
    CHECK(stress_factor({0.3, 5., 0.}, l) < normal);
    CHECK(stress_factor({0.3, 0., 5.}, l) < normal);
    l.room = 40.;
    CHECK(stress_factor({0.3, 0., 0.}, l) < normal);
}

TEST_CASE("The stress balance works with other materials than PETG", "[StressBalance]")
{
    // The fan speeds while extruding between the first layers and the top
    auto fans = [](const std::string &gcode) {
        std::set<int> out;
        int           fan = 0;
        GCodeReader   reader;
        reader.parse_buffer(gcode, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
            float s = 0.f;
            if (line.cmd_is("M106") && line.raw().find("P2") == std::string::npos && line.has_value('S', s))
                fan = int(s);
            else if (line.extruding(self) && self.z() > 2. && self.z() < 40.)
                out.insert(fan);
        });
        return out;
    };
    SECTION("ABS") {
        const std::string gcode = slice({box()}, petg({{"stress_balance", "1"}, {"filament_type", "ABS"}, {"hot_plate_temp", "100"}}));
        CHECK(gcode.find("; stress balance: risk") != std::string::npos);
        CHECK(fans(gcode) == std::set<int>{0});
        CHECK(gcode.find("M140 S105 ; stress balance") != std::string::npos);
    }
    SECTION("PLA keeps half of its cooling and a bed on which it stays firm") {
        const std::string gcode = slice({box()}, petg({{"stress_balance", "1"}, {"filament_type", "PLA"}, {"hot_plate_temp", "60"}, {"reduce_fan_stop_start_freq", "1"}, {"stress_balance_target", "5%"},
                                                       {"fan_min_speed", "100"}, {"fan_max_speed", "100"}, {"stress_balance_max_bed", "20"}}));
        CHECK(gcode.find("; stress balance: risk") != std::string::npos);
        REQUIRE_FALSE(fans(gcode).empty());
        CHECK(*fans(gcode).begin() >= 127);
        CHECK(gcode.find("M140 S65 ; stress balance") != std::string::npos);
    }
}

TEST_CASE("Slower walls and extra flow keep the path and the speed limits", "[StressBalance]")
{
    const std::string plain = slice({box()}, petg());
    const std::string gcode = slice({box()}, petg({{"stress_balance", "1"}, {"stress_balance_slowdown", "50%"}, {"stress_balance_corner_flow", "4%"}}));
    auto measure = [](const std::string &text, double &length, double &e, double &fastest) {
        GCodeReader reader;
        reader.parse_buffer(text, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
            if (line.extruding(self) && line.dist_XY(self) > 0.) {
                length += line.dist_XY(self), e += line.dist_E(self);
                fastest = std::max<double>(fastest, line.new_F(self));
            }
        });
    };
    double l0 = 0., l1 = 0., e0 = 0., e1 = 0., f0 = 0., f1 = 0.;
    measure(plain, l0, e0, f0);
    measure(gcode, l1, e1, f1);
    CHECK_THAT(l1, WithinRel(l0, 1e-3));
    CHECK(e1 > e0);
    CHECK(e1 < e0 * 1.04);
    CHECK(f1 <= f0 + 1.);
}

TEST_CASE("Stress relieved infill works with every infill pattern", "[StressBalance]")
{
    const t_config_enum_values &patterns = ConfigOptionEnum<InfillPattern>::get_enum_values();
    const std::string pattern = GENERATE("grid", "gyroid", "crosshatch", "honeycomb", "3dhoneycomb", "adaptivecubic", "supportcubic", "lightning",
                                         "concentric", "cubic", "triangles", "tri-hexagon", "rectilinear", "line", "zigzag", "crosszag", "lockedzag",
                                         "hilbertcurve", "archimedeanchords", "octagramspiral", "lateral-lattice", "lateral-honeycomb", "tpmsd", "tpmsfk", "spiralinset",
                                         "quartercubic", "alignedrectilinear");
    CAPTURE(pattern);
    REQUIRE(patterns.count(pattern) == 1);
    Print print;
    init_and_process_print({box()}, print, petg({{"stress_infill", "1"}, {"sparse_infill_pattern", pattern}}));
    Print plain;
    init_and_process_print({box()}, plain, petg({{"sparse_infill_pattern", pattern}}));
    // Gaps at half height, none directly below the solid top.
    CHECK(sparse_area(print, 20.1) < sparse_area(plain, 20.1) - 20.);
    double top = 0.;
    for (const Layer *layer : plain.objects().front()->layers())
        for (const Surface &s : layer->regions().front()->fill_surfaces.surfaces)
            if (s.surface_type == stInternal)
                top = layer->print_z;
    CHECK_THAT(sparse_area(print, top), WithinRel(sparse_area(plain, top), 0.02));
    auto has_infill = [](const Print &p, double z) {
        for (const Layer *layer : p.objects().front()->layers())
            if (std::abs(layer->print_z - z) < 0.16 && !layer->regions().front()->fills.entities.empty())
                return true;
        return false;
    };
    // Lightning leaves the middle of the part empty on its own.
    CHECK(has_infill(print, 20.1) == has_infill(plain, 20.1));
    CHECK(has_infill(print, top));
}

TEST_CASE("Stress relieved infill leans out by at most 45 degrees", "[StressBalance]")
{
    Print print;
    init_and_process_print({box()}, print, petg({{"stress_infill", "1"}, {"sparse_infill_pattern", "gyroid"}}));
    const auto layers = print.objects().front()->layers();
    auto area = [](const ExPolygons &e) { return ::Slic3r::area(e) * SCALING_FACTOR * SCALING_FACTOR; };
    ExPolygons below;
    for (const Layer *layer : layers) {
        ExPolygons sparse, all;
        for (const Surface &s : layer->regions().front()->fill_surfaces.surfaces) {
            all.push_back(s.expolygon);
            if (s.surface_type == stInternal)
                sparse.push_back(s.expolygon);
        }
        // Everything printed inside the walls stands on the infill or the walls below, give or take one layer height (plus the rounding of slivers).
        INFO("z " << layer->print_z);
        if (!below.empty())
            CHECK(area(diff_ex(all, offset_ex(below, scaled<float>(layer->height + 0.45)))) < 1.);
        below = diff_ex(layer->lslices, diff_ex(layer->regions().front()->fill_expolygons, all));
    }
}

TEST_CASE("Stress relieved infill is off by default and can be undone", "[StressBalance]")
{
    Print print;
    Model model;
    init_print({box()}, print, model, petg({{"stress_infill", "1"}}));
    print.process();
    const double relieved = sparse_area(print, 20.1);
    print.apply(model, petg());
    print.process();
    const double full = sparse_area(print, 20.1);
    Print plain;
    init_and_process_print({box()}, plain, petg());
    CHECK(relieved < full);
    CHECK_THAT(full, WithinRel(sparse_area(plain, 20.1), 1e-6));
}

// Fan and nozzle while extruding, at places of a calibration part
template<class Visitor> void visit_calibration(const std::string &gcode, Visitor visitor)
{
    double      fan = 0., nozzle = 0.;
    GCodeReader reader;
    reader.parse_buffer(gcode, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        float s = 0.f;
        if ((line.cmd_is("M104") || line.cmd_is("M109")) && line.has_value('S', s) && s > 150)
            nozzle = s;
        else if (line.cmd_is("M106") && line.has_value('S', s) && !line.has('P'))
            fan = s;
        else if (line.cmd_is("M107"))
            fan = 0.;
        else if (line.extruding(self))
            visitor(0.5 * (self.y() + line.new_Y(self)), self.z(), fan, nozzle);
    });
}

TEST_CASE("The stress calibration prints each strip with its own share of the formula", "[StressBalance]")
{
    Print print;
    Model model;
    std::vector<TriangleMesh> bars;
    for (int i = 0; i < STRESS_STRIPS; ++i)
        bars.push_back(make_cube(40, 5 + 0.01 * i, 8));
    // A bridge on top of each
    for (TriangleMesh &bar : bars) {
        for (int i = 0; i < 2; ++i) {
            TriangleMesh pillar = make_cube(5, 5, 4.1);
            pillar.translate(35.f * i, 0.f, 7.9f);
            bar.merge(pillar);
        }
        TriangleMesh deck = make_cube(40, 5, 2);
        deck.translate(0.f, 0.f, 12.f);
        bar.merge(deck);
    }
    DynamicPrintConfig config = petg({{"layer_height", "0.2"}, {"initial_layer_print_height", "0.2"}, {"reduce_fan_stop_start_freq", "1"}, {"print_sequence", "by object"},
                                      {"use_relative_e_distances", "1"}, {"gcode_flavor", "klipper"}, {"printable_area", "0x0,220x0,220x220,0x220"}, {"skirt_loops", "0"},
                                      {"enable_overhang_bridge_fan", "1"}, {"overhang_fan_speed", "80"}});
    config.set_key_value("nozzle_temperature_range_high", new ConfigOptionInts{300});
    config.set_key_value("nozzle_temperature_initial_layer", new ConfigOptionInts{250});
    init_print(std::move(bars), print, model, config);
    for (int i = 0; i < STRESS_STRIPS; ++i)
        model.objects[i]->instances.front()->set_offset(Vec3d(100., 20. + 85. * i, model.objects[i]->instances.front()->get_offset().z()));
    print.apply(model, config);
    Calib_Params params;
    params.mode  = CalibMode::Calib_Stress;
    params.start = 100., params.end = 0.;
    print.set_calib_params(params);
    print.process();
    const std::string text = Slic3r::Test::gcode(print);

    std::array<int, STRESS_STRIPS> seen{}, wrong{};
    visit_calibration(text, [&](double y, double z, double fan, double nozzle) {
        if (z < 2.5 || z > 7.)
            return;
        const int strip = std::clamp(int(std::lround((y - 20.) / 85.)), 0, STRESS_STRIPS - 1);
        ++seen[strip];
        wrong[strip] += std::abs(fan - std::round((1. - 0.5 * strip) * 255.)) > 1. || nozzle != 240. + 4. * strip;
    });
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        CAPTURE(i);
        CHECK(seen[i] > 0);
        CHECK(wrong[i] == 0);
    }
    // A bridge keeps its fan at strip 1 and gets 25 and 50 % less at strips 2 and 3.
    const std::vector<double> bridges = bridge_fans(text);
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        CAPTURE(i);
        CHECK(std::any_of(bridges.begin(), bridges.end(), [i](double fan) { return std::abs(fan - 204. * (1. - 0.25 * i)) < 1.5; }));
    }
    CHECK(std::all_of(bridges.begin(), bridges.end(), [](double fan) { return fan > 100.; }));
    // Between the strips: the bed of the next one, cleaning lines, no slow M109
    auto count = [&text](const std::string &what) {
        int n = 0;
        for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++n;
        return n;
    };
    CHECK(count("% of the formula") == STRESS_STRIPS - 1);
    CHECK(count("TEMPERATURE_WAIT SENSOR=extruder") == STRESS_STRIPS - 1);
    CHECK(count("M190 S82.5") == 1);
    CHECK(count("M190 S85.0") == 1);
}

TEST_CASE("The steps read at the stress calibration give the effect of the formula", "[StressBalance]")
{
    // Calculated lifts of 3.26, 1.67 and 0.37 mm (bluewhale/modell/gabel_rechnung.py); the steps are 0.28 mm high
    StressReadings readings;
    readings.step       = {10, 4, 0};
    StressResult result = evaluate_stress(readings, stress_material("PETG"));
    REQUIRE(result.valid);
    CHECK_THAT(result.tension.effect, WithinAbs(1., 0.1));
    CHECK(result.tension.error < 0.2);
    CHECK(result.verdict == StressVerdict::Works);
    CHECK_FALSE(result.uneven);

    // A table that is not flat or a bent grip moves all strips alike.
    readings.step = {10, 5, 1};
    const double low = evaluate_stress(readings, stress_material("PETG")).tension.effect;
    readings.step = {11, 6, 2};
    CHECK_THAT(evaluate_stress(readings, stress_material("PETG")).tension.effect, WithinAbs(low, 1e-9));

    // A colder room bends the strips more, which is not the fault of the filament.
    readings.step = {11, 6, 0};
    readings.room = 18.;
    CHECK_THAT(evaluate_stress(readings, stress_material("PETG")).tension.effect, WithinAbs(1., 0.1));
    readings.room = 24.;

    readings.step = {9, 8, 6};
    CHECK(evaluate_stress(readings, stress_material("PETG")).verdict == StressVerdict::Works);
    readings.step = {9, 8, 7};
    CHECK(evaluate_stress(readings, stress_material("PETG")).verdict == StressVerdict::Unclear);
    readings.step = {9, 9, 8};
    CHECK(evaluate_stress(readings, stress_material("PETG")).verdict == StressVerdict::NoEffect);

    // The formula changes nothing, or even the wrong way
    readings.step = {3, 3, 3};
    CHECK_THAT(evaluate_stress(readings, stress_material("PETG")).tension.effect, WithinAbs(0., 1e-9));
    readings.step = {1, 2, 4};
    result        = evaluate_stress(readings, stress_material("PETG"));
    CHECK_THAT(result.tension.effect, WithinAbs(0., 1e-9));
    CHECK(result.verdict == StressVerdict::NoEffect);

    // The middle strip was misread
    readings.step = {9, 0, 0};
    CHECK(evaluate_stress(readings, stress_material("PETG")).uneven);

    // Missing and impossible values
    readings.step = {5, -1, 0};
    CHECK_FALSE(evaluate_stress(readings, stress_material("PETG")).valid);
    readings.step = {STRESS_STEPS + 1, 4, 0};
    CHECK_FALSE(evaluate_stress(readings, stress_material("PETG")).valid);
    CHECK_FALSE(evaluate_stress(StressReadings{}, stress_material("PETG")).valid);

    // Above the fine steps a step counts twice.
    CHECK_THAT(stress_step_height(STRESS_FINE_STEPS), WithinAbs(3.76, 1e-9));
    CHECK_THAT(stress_step_height(STRESS_STEPS), WithinAbs(STRESS_DECK_Z, 1e-9));
    // The first number in front of the foot belongs to the first step that is too high.
    CHECK(stress_step_of_number(STRESS_LAST_NUMBER) == STRESS_STEPS);
    CHECK_FALSE(evaluate_stress({{stress_step_of_number(0), 2, 1}}, stress_material("PETG")).valid);

    // Two measurements: the one that shows the weaker effect sets the formula, an incomplete one does not count.
    const StressMaterial petg_values = stress_material("PETG");
    const StressRounds   both        = evaluate_stress_rounds({{{10, 5, 1}, {12, 9, 7}}}, 24., petg_values);
    CHECK(both.used == 1);
    CHECK_THAT(both.effect, WithinAbs(weighted_effect(both.round[1].tension), 1e-9));
    CHECK(both.effect < weighted_effect(both.round[0].tension));
    CHECK(evaluate_stress_rounds({{{10, 5, 1}, {12, 0, 7}}}, 24., petg_values).used == 0);
    CHECK_FALSE(evaluate_stress_rounds({}, 24., petg_values).valid());

    // The more a value scatters, the less it counts.
    StressEffect effect{true, 2., 0.};
    CHECK_THAT(weighted_effect(effect), WithinAbs(2., 1e-3));
    effect.error = 0.5;
    CHECK_THAT(weighted_effect(effect), WithinAbs(1.5, 1e-9));
}

TEST_CASE("The stress calibration can be evaluated for every material", "[StressBalance]")
{
    const std::string type = GENERATE("PLA", "PETG-CF", "ABS", "ASA", "HIPS", "PC", "PA6", "PA6-CF", "PP", "PE", "POM", "TPU", "PEI-1010", "PEEK", "PPS");
    CAPTURE(type);
    const StressMaterial material = stress_material(type);
    StressReadings       readings;
    readings.step = {};
    for (int i = 0; i < STRESS_STRIPS; ++i)
        while (readings.step[i] < STRESS_STEPS && stress_step_height(readings.step[i] + 1) <= material.lift[i])
            ++readings.step[i];
    // A part that bends as calculated leaves the formula as it is.
    const StressResult result = evaluate_stress(readings, material);
    REQUIRE(result.valid);
    CHECK_THAT(weighted_effect(result.tension), WithinAbs(1., 0.16));
    CHECK_FALSE(result.uneven);
    CHECK(result.verdict != StressVerdict::NoEffect);

    // All strips at the top of the stair say nothing.
    readings.step = {STRESS_STEPS, STRESS_STEPS, STRESS_STEPS};
    const StressResult top = evaluate_stress(readings, material);
    CHECK(top.verdict == StressVerdict::Unclear);
    CHECK(top.coarse);
    CHECK_THAT(weighted_effect(top.tension), WithinAbs(1., 0.01));
}

TEST_CASE("A higher measured crack risk makes the balance do more", "[StressBalance]")
{
    auto risk = [](const char *scale) {
        Print print;
        Model model;
        init_print({box()}, print, model, petg({{"stress_balance", "1"}, {"stress_balance_risk_scale", scale}}));
        print.process();
        const std::string text = Slic3r::Test::gcode(print);
        const size_t      at   = text.find("; stress balance: risk ");
        REQUIRE(at != std::string::npos);
        return std::stoi(text.substr(at + 23));
    };
    CHECK_THAT(double(risk("200%")), WithinAbs(2. * risk("100%"), 1.5));
}

namespace {

std::vector<StressRisk::Finding> stress_findings(TriangleMesh mesh, const DynamicPrintConfig &config, std::string *warning = nullptr)
{
    Print print;
    Model model;
    init_print({std::move(mesh)}, print, model, config);
    print.process();
    const auto risk = StressRisk::create(print, nullptr, 240., 80.);
    REQUIRE(risk);
    if (warning)
        *warning = risk->warning();
    return risk->findings();
}

} // namespace

TEST_CASE("The check before printing names the parts that can crack or come loose", "[StressBalance]")
{
    std::string warning;
    SECTION("on by default, and it can be turned off")
    {
        CHECK_FALSE(stress_findings(box(), petg(), &warning).empty());
        CHECK_FALSE(warning.empty());
        CHECK(stress_findings(box(), petg({{"stress_check", "0"}}), &warning).empty());
        CHECK(warning.empty());
    }
    SECTION("a tall box can crack")
    {
        const auto found = stress_findings(box(), petg({{"stress_check", "1"}}), &warning);
        REQUIRE(found.size() == 1);
        CHECK(found.front().crack > 0.1);
        CHECK(found.front().crack_z > 0.);
        CHECK(found.front().crack_z < 50.);
        CHECK(warning.find("can crack") != std::string::npos);
        CHECK(warning.find("run the stress calibration once, and then turn on stress balancing") != std::string::npos);
    }
    SECTION("a calibrated user is only told to turn the balance on")
    {
        stress_findings(box(), petg({{"stress_check", "1"}, {"stress_balance_number_1", "12"}, {"stress_balance_number_2", "7"}, {"stress_balance_number_3", "2"}}), &warning);
        CHECK(warning.find("turn on stress balancing for this print") != std::string::npos);
        CHECK(warning.find("calibration") == std::string::npos);
    }
    SECTION("a flat part is not at risk")
        CHECK(stress_findings(make_cube(100, 100, 3), petg({{"stress_check", "1"}}), &warning).empty());
    SECTION("a large part pulls more at a corner, and the limit decides")
    {
        const auto strict = stress_findings(make_cube(120, 80, 50), petg({{"stress_check", "1"}, {"stress_check_limit", "10%"}, {"brim_type", "no_brim"}}), &warning);
        REQUIRE(strict.size() == 1);
        CHECK(strict.front().side_x != 0);
        CHECK(strict.front().side_y != 0);
        CHECK(warning.find("corner is at risk") != std::string::npos);
        const double small = stress_findings(box(), petg({{"stress_check", "1"}, {"brim_type", "no_brim"}})).front().pull;
        CHECK(strict.front().pull > 1.2 * small);
        stress_findings(make_cube(120, 80, 50), petg({{"stress_check", "1"}, {"stress_check_limit", "150%"}, {"brim_type", "no_brim"}}), &warning);
        CHECK(warning.find("come loose") == std::string::npos);
    }
    SECTION("a brim that touches the part holds it, one with a gap does not")
    {
        auto pull = [](const char *gap) {
            return stress_findings(box(), petg({{"stress_check", "1"}, {"brim_type", "outer_only"}, {"brim_width", "6"}, {"brim_object_gap", gap}})).front().pull;
        };
        CHECK(pull("0") < 0.9 * pull("0.3"));
    }
}
