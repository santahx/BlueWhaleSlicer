#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/Bluewhale/StressRisk.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/ExPolygon.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libvgcode/include/GCodeInputData.hpp"
#include "libvgcode/include/PathVertex.hpp"
#include "libvgcode/include/Types.hpp"
#include "libvgcode/include/Viewer.hpp"
#include "slic3r/GUI/LibVGCode/LibVGCodeWrapper.hpp"

#include "../fff_print/test_helpers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <string>

using namespace Slic3r;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using libvgcode::EGCodeExtrusionRole;

namespace {

DynamicPrintConfig petg(std::initializer_list<ConfigBase::SetDeserializeItem> extra = {})
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_deserialize_strict({{"filament_type", "PETG"}, {"nozzle_temperature", "240"}, {"nozzle_temperature_initial_layer", "240"},
        {"nozzle_temperature_range_high", "260"}, {"hot_plate_temp", "80"}, {"hot_plate_temp_initial_layer", "80"}, {"curr_bed_type", "High Temp Plate"},
        {"fan_min_speed", "30"}, {"fan_max_speed", "30"}, {"layer_height", "0.3"}, {"initial_layer_print_height", "0.3"}, {"skirt_loops", "0"},
        {"stress_balance_target", "15%"}, {"use_relative_e_distances", "1"}, {"layer_change_gcode", "G92 E0"}});
    config.set_deserialize_strict(extra);
    return config;
}

struct Sum
{
    std::array<double, libvgcode::TIME_MODES_COUNT> times{};
    double volume = 0.;
    double top    = 0.;
};

std::map<EGCodeExtrusionRole, Sum> sums(const libvgcode::GCodeInputData &data)
{
    std::map<EGCodeExtrusionRole, Sum> out;
    for (size_t i = 1; i < data.vertices.size(); ++i) {
        const libvgcode::PathVertex &v = data.vertices[i], &u = data.vertices[i - 1];
        if (!v.is_extrusion())
            continue;
        Sum &sum = out[v.role];
        for (size_t m = 0; m < v.times.size(); ++m)
            sum.times[m] += v.times[m];
        sum.volume += v.mm3_per_mm * std::hypot(v.position[0] - u.position[0], v.position[1] - u.position[1], v.position[2] - u.position[2]);
        sum.top = std::max<double>(sum.top, v.position[2]);
    }
    return out;
}

} // namespace

TEST_CASE("The preview takes the outer wall at risk off the outer wall", "[StressPreview]")
{
    Print print;
    Model model;
    // A tall box, which the model finds at risk, and a low one, which it does not.
    Test::init_print({make_cube(50, 50, 50), make_cube(50, 50, 3)}, print, model, petg());
    GCodeProcessorResult result;
    Test::gcode(print, &result);
    REQUIRE(result.stress_risk);

    const libvgcode::Viewer viewer;
    const auto split = libvgcode::convert(result, {"#FFFFFF"}, {}, viewer);
    const double share = result.stress_risk->share_of_outer_wall(result.moves);
    result.stress_risk.reset();
    const auto whole = libvgcode::convert(result, {"#FFFFFF"}, {}, viewer);

    auto after = sums(split), before = sums(whole);
    const Sum risk = after[EGCodeExtrusionRole::StressRisk], rest = after[EGCodeExtrusionRole::ExternalPerimeter], wall = before[EGCodeExtrusionRole::ExternalPerimeter];
    CHECK(before.count(EGCodeExtrusionRole::StressRisk) == 0);
    REQUIRE(risk.volume > 0.);
    REQUIRE(rest.volume > 0.);
    CHECK_THAT(risk.volume + rest.volume, WithinRel(wall.volume, 1e-3));
    CHECK_THAT(risk.volume / wall.volume, WithinAbs(share, 1e-3));
    for (size_t m = 0; m < wall.times.size(); ++m)
        CHECK_THAT(risk.times[m] + rest.times[m], WithinRel(wall.times[m], 1e-3));
    // Time goes with the length, not to the piece at which a move happens to end.
    CHECK_THAT(risk.times[0] / wall.times[0], WithinAbs(share, 0.1));
    for (const auto &[role, sum] : before)
        if (role != EGCodeExtrusionRole::ExternalPerimeter) {
            CHECK_THAT(after[role].times[0], WithinRel(sum.times[0], 1e-6));
            CHECK_THAT(after[role].volume, WithinRel(sum.volume, 1e-6));
        }

    // Every piece at risk belongs to the tall box.
    const PrintObject &low   = print.objects()[0]->height() < print.objects()[1]->height() ? *print.objects()[0] : *print.objects()[1];
    const Vec2d        shift = unscale(low.instances().front().shift);
    const BoundingBox  outline = get_extents(low.layers().front()->lslices);
    const BoundingBoxf box(unscale(outline.min) + shift, unscale(outline.max) + shift);
    bool on_low_box = false, in_two_colors = false;
    for (size_t i = 1; i < split.vertices.size(); ++i) {
        const libvgcode::PathVertex &v = split.vertices[i];
        if (v.role != EGCodeExtrusionRole::StressRisk)
            continue;
        on_low_box |= box.contains(Vec2d(v.position[0], v.position[1]));
        in_two_colors |= split.vertices[i - 1].role == EGCodeExtrusionRole::ExternalPerimeter && split.vertices[i - 1].gcode_id == v.gcode_id;
    }
    CHECK_FALSE(on_low_box);
    CHECK(in_two_colors);
}

TEST_CASE("The stress risk is shown with and without the balance, and only for PETG", "[StressPreview]")
{
    auto share = [](const DynamicPrintConfig &config) {
        Print print;
        Model model;
        Test::init_print({make_cube(50, 50, 50)}, print, model, config);
        GCodeProcessorResult result;
        Test::gcode(print, &result);
        return result.stress_risk ? result.stress_risk->share_of_outer_wall(result.moves) : -1.;
    };
    const double off = share(petg()), on = share(petg({{"stress_balance", "1"}}));
    CHECK(off > 0.);
    CHECK(on >= 0.);
    CHECK(on < off);
    CHECK(share(petg({{"filament_type", "PLA"}})) == -1.);
}
