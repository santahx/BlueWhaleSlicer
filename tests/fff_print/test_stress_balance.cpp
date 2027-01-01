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
        // Everything printed inside the walls stands on the infill below, give or take one layer height (plus the rounding of slivers).
        if (!below.empty())
            CHECK(area(diff_ex(all, offset_ex(below, scaled<float>(layer->height + 0.45)))) < 1.);
        below = all;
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

TEST_CASE("The stress calibration prints each segment with its own value", "[StressBalance]")
{
    Print print;
    Model model;
    init_print({make_cube(20, 20, 42)}, print, model, petg());
    Calib_Params params;
    params.mode = CalibMode::Calib_Stress;
    params.start = 0., params.end = 6., params.step = 3.;
    const bool nozzle = GENERATE(true, false);
    params.test_model = nozzle ? 1 : 0;
    if (!nozzle)
        params.end = 60., params.step = 30.;
    print.set_calib_params(params);
    print.process();
    const std::string text = Slic3r::Test::gcode(print);
    std::array<double, 3> value{-1., -1., -1.};
    double                now = 0.;
    GCodeReader           reader;
    reader.parse_buffer(text, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        float s = 0.f;
        if ((nozzle ? line.cmd_is("M104") || line.cmd_is("M109") : line.cmd_is("M106")) && line.has_value('S', s) && (!nozzle || s > 150))
            now = s;
        else if (line.cmd_is("M107") && !nozzle)
            now = 0.;
        else if (line.extruding(self))
            for (int i = 0; i < 3; ++i)
                if (std::abs(self.z() - (i * 12. + 6.)) < 1.)
                    value[i] = now;
    });
    for (int i = 0; i < 3; ++i) {
        CAPTURE(nozzle, i);
        CHECK_THAT(value[i], WithinAbs(nozzle ? 240. + 3. * i : std::round(i * 0.3 * 255.), 1.));
    }
}

TEST_CASE("The stress calibration finds the effect behind the breaking loads", "[StressBalance]")
{
    std::vector<double> grams;
    for (int i = 0; i < 6; ++i)
        grams.push_back(1700. * std::exp(1.5 * 0.0056 * 3. * i));
    grams[2] = 0.; // not measured
    const StressTestResult result = evaluate_stress_test(true, 0., 3., grams);
    REQUIRE(result.valid);
    CHECK_THAT(result.effect, WithinRel(1.5, 1e-3));
    CHECK_THAT(result.best, WithinAbs(15., 1e-9));
    CHECK_FALSE(evaluate_stress_test(true, 0., 3., {1700., 0., 0.}).valid);
}
