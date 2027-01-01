#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/Bluewhale/StressBalance.hpp"
#include "libslic3r/Bluewhale/StressCalibration.hpp"
#include "libslic3r/Bluewhale/StressModel.hpp"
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

TEST_CASE("The stress balance leaves materials other than PETG alone", "[StressBalance]")
{
    const std::string gcode = slice({box()}, petg({{"stress_balance", "1"}, {"filament_type", "PLA"}}));
    CHECK(gcode.find("; stress balance") == std::string::npos);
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

TEST_CASE("The stress calibration prints each strip with its own fan speed", "[StressBalance]")
{
    Print        print;
    Model        model;
    // Five bars where the strips are, and the front edge where the wedge is
    TriangleMesh part = make_cube(40, 3, 5);
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        TriangleMesh bar = make_cube(40, 5, 16);
        bar.translate(0.f, float(STRESS_STRIP_FIRST + i * STRESS_STRIP_PITCH - 2.5), 0.f);
        part.merge(bar);
    }
    init_print({part}, print, model, petg());
    Calib_Params params;
    params.mode       = CalibMode::Calib_Stress;
    params.test_model = int(StressTest::Tension);
    params.start = 0., params.end = 60.;
    print.set_calib_params(params);
    print.process();
    const std::string  text = Slic3r::Test::gcode(print);
    double             low = 1e9, high = -1e9;
    visit_calibration(text, [&](double y, double, double, double) { low = std::min(low, y), high = std::max(high, y); });
    const double       front = high + 0.5 - (STRESS_STRIP_FIRST + 4 * STRESS_STRIP_PITCH + 2.5);
    std::array<int, 5> seen{}, wrong{};
    visit_calibration(text, [&](double y, double z, double fan, double nozzle) {
        if (z < STRESS_STRIP_Z + 0.5)
            return;
        const int strip = stress_strip(y - front);
        ++seen[strip];
        wrong[strip] += std::abs(fan - std::round(strip * 0.15 * 255.)) > 1. || nozzle != 240.;
    });
    for (int i = 0; i < 5; ++i) {
        CAPTURE(i, low, high);
        CHECK(seen[i] > 0);
        CHECK(wrong[i] == 0);
    }
}

TEST_CASE("The break test prints every combination of fan and nozzle", "[StressBalance]")
{
    Print print;
    Model model;
    init_print({make_cube(20, 20, 48)}, print, model, petg());
    Calib_Params params;
    params.mode       = CalibMode::Calib_Stress;
    params.test_model = int(StressTest::Bond);
    params.start = 0., params.end = 60., params.stress_nozzle_low = -10., params.stress_nozzle_high = 10.;
    print.set_calib_params(params);
    print.process();
    std::set<std::pair<int, int>> combinations;
    visit_calibration(Slic3r::Test::gcode(print), [&](double, double z, double fan, double nozzle) {
        const double inside = std::fmod(z, STRESS_BOND_SEGMENT);
        if (inside < 2. || inside > 10.)
            return;
        const int s = stress_bond_segment(z);
        REQUIRE_THAT(fan, WithinAbs(STRESS_BOND_FAN_HIGH[s] ? 153. : 0., 1.));
        REQUIRE_THAT(nozzle, WithinAbs(STRESS_BOND_NOZZLE_HIGH[s] ? 250. : 230., 1.));
        combinations.emplace(int(fan), int(nozzle));
    });
    CHECK(combinations.size() == 4);
}

TEST_CASE("The strips give the effect of the fan on the tension", "[StressBalance]")
{
    // Calculated bends for 0, 15, 30, 45 and 60 % fan (bluewhale/modell/stress_reference.py)
    const StressEffect reference = evaluate_stress_strips(0., 60., 24., {0.84, 1.28, 1.49, 1.64, 1.75});
    REQUIRE(reference.valid);
    CHECK_THAT(reference.effect, WithinAbs(1., 0.03));
    CHECK(reference.error < 0.1);
    // The same strips with a fan that acts half as much, and with a colder room
    CHECK_THAT(evaluate_stress_strips(0., 60., 24., {0.84, 1.09, 1.23, 1.33, 1.42}).effect, WithinAbs(0.77, 0.03));
    CHECK_THAT(evaluate_stress_strips(0., 60., 18., {1.10, 1.59, 1.81, 1.96, 2.08}).effect, WithinAbs(1., 0.03));
    // Gaps without a trend, and too few of them
    CHECK_THAT(evaluate_stress_strips(0., 60., 24., {1., 1., 1., 1., 1.}).effect, WithinAbs(0., 1e-9));
    CHECK_FALSE(evaluate_stress_strips(0., 60., 24., {1., 0., 0., 0., 1.5}).valid);
}

TEST_CASE("The break test separates fan, nozzle and height", "[StressBalance]")
{
    std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> grams;
    for (int s = 0; s < STRESS_BOND_SEGMENTS; ++s)
        for (double &g : grams[s])
            g = 1700. * std::exp(1.5 * 0.0048 * (STRESS_BOND_NOZZLE_HIGH[s] ? 10. : -10.) -
                                 0.5 * 0.65 * (STRESS_BOND_FAN_HIGH[s] ? std::pow(0.6, 0.7) : 0.) - 0.05 * s);
    grams[2][1] = 0.; // not measured
    const StressBondResult result = evaluate_stress_bond(0., 60., -10., 10., grams);
    REQUIRE(result.fan.valid);
    REQUIRE(result.nozzle.valid);
    CHECK_THAT(result.nozzle.effect, WithinRel(1.5, 1e-3));
    CHECK_THAT(result.fan.effect, WithinRel(0.5, 1e-3));
    CHECK_FALSE(evaluate_stress_bond(0., 60., -10., 10., {}).fan.valid);
}

TEST_CASE("The formula part prints strips first and columns above them", "[StressBalance]")
{
    Print        print;
    Model        model;
    TriangleMesh part = make_cube(40, 3, 5);
    for (int i = 0; i < STRESS_STRIPS; ++i) {
        TriangleMesh bar = make_cube(40, 5, 16);
        bar.translate(0.f, float(STRESS_STRIP_FIRST + i * STRESS_STRIP_PITCH - 2.5), 0.f);
        part.merge(bar);
    }
    TriangleMesh column = make_cube(40, 10, STRESS_FORMULA_BASE + 48.);
    column.translate(0.f, float(STRESS_STRIP_FIRST + STRESS_STRIPS * STRESS_STRIP_PITCH - 5.), 0.f);
    part.merge(column);
    // The layers are so long that the fan would stop without reduce_fan_stop_start_freq.
    init_print({part}, print, model, petg({{"layer_height", "0.2"}, {"initial_layer_print_height", "0.2"}, {"reduce_fan_stop_start_freq", "1"}}));
    Calib_Params params;
    params.mode       = CalibMode::Calib_Stress;
    params.test_model = int(StressTest::Formula);
    params.start = 0., params.end = 60., params.stress_nozzle_low = -10., params.stress_nozzle_high = 10.;
    print.set_calib_params(params);
    print.process();
    const std::string text = Slic3r::Test::gcode(print);
    double            high = -1e9;
    visit_calibration(text, [&](double y, double, double, double) { high = std::max(high, y); });
    const double      front = high + 0.5 - (STRESS_STRIP_FIRST + STRESS_STRIPS * STRESS_STRIP_PITCH + 5.);
    std::array<int, STRESS_STRIPS + STRESS_BOND_SEGMENTS + 1> seen{}, wrong{};
    visit_calibration(text, [&](double y, double z, double fan, double nozzle) {
        int    place;
        double expected_fan, expected_nozzle = 240.;
        if (z > STRESS_FORMULA_BASE + 0.1) {
            const double above = z - STRESS_FORMULA_BASE, inside = std::fmod(above, STRESS_BOND_SEGMENT);
            if (inside < 2. || inside > 10.)
                return;
            const int s     = stress_bond_segment(above);
            place           = STRESS_STRIPS + s;
            expected_fan    = STRESS_BOND_FAN_HIGH[s] ? 153. : 0.;
            expected_nozzle = STRESS_BOND_NOZZLE_HIGH[s] ? 250. : 230.;
        } else if (z > STRESS_STRIP_Z + 0.5 && z < STRESS_FORMULA_BASE - 0.1) {
            const bool column = stress_formula_column(y - front);
            place             = column ? STRESS_STRIPS + STRESS_BOND_SEGMENTS : stress_strip(y - front);
            expected_fan      = column ? std::round(0.3 * 255.) : std::round(place * 0.15 * 255.);
        } else
            return;
        ++seen[place];
        wrong[place] += std::abs(fan - expected_fan) > 1. || std::abs(nozzle - expected_nozzle) > 1.;
    });
    for (size_t i = 0; i < seen.size(); ++i) {
        CAPTURE(i);
        CHECK(seen[i] > 0);
        CHECK(wrong[i] == 0);
    }
}

TEST_CASE("The formula part gives every measurable value of the formula", "[StressBalance]")
{
    const StressFormulaRange range{0., 60., -10., 10., 250., 24.};
    // Twice the calculated bend, and columns that hold 20 % less than calculated, half as sensitive to the fan
    const std::vector<double> gaps{1.68, 2.56, 2.98, 3.28, 3.50};
    std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> grams;
    for (int s = 0; s < STRESS_BOND_SEGMENTS; ++s)
        for (double &g : grams[s])
            g = 0.8 * 2150. * std::exp(0.0053 * (10. + (STRESS_BOND_NOZZLE_HIGH[s] ? 10. : -10.)) -
                                       0.36 * ((STRESS_BOND_FAN_HIGH[s] ? std::pow(0.6, 0.7) : 0.) - std::pow(0.3, 0.7)));
    const StressFormulaResult result = evaluate_stress_formula(range, gaps, grams);
    REQUIRE(result.valid);
    CHECK_THAT(result.risk.effect, WithinRel(2. / 0.8, 0.02));
    CHECK_THAT(result.tension.effect, WithinAbs(1., 0.03));
    CHECK_THAT(result.fan.effect, WithinRel(0.5, 1e-3));
    CHECK_THAT(result.nozzle.effect, WithinRel(1., 1e-3));
    CHECK_FALSE(evaluate_stress_formula(range, {}, grams).valid);
    CHECK_FALSE(evaluate_stress_formula(range, gaps, {}).valid);

    // The more a value scatters, the less it counts.
    StressEffect effect{true, 2., 0.};
    CHECK_THAT(weighted_effect(effect), WithinAbs(2., 1e-3));
    effect.error = 0.5;
    CHECK_THAT(weighted_effect(effect), WithinAbs(1.5, 1e-9));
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
