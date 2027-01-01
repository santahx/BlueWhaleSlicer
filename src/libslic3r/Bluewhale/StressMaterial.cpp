#include "StressMaterial.hpp"

#include "libslic3r/PrintConfig.hpp"

#include <boost/algorithm/string/predicate.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace Slic3r { namespace Bluewhale {

namespace {

struct Entry
{
    std::vector<std::string> names; // beginnings of the type
    double solid, modulus, expansion, weld, density, heat, conduction, relaxed, bed, nozzle, min_fan, fan_tension, fan_bond, nozzle_bond;
    std::array<double, 3> lift, lift_filled;
    double lift_room;
};

// Written by bluewhale/modell/materialien.py, which also names the sources. Values of a material class, not of a brand.
const std::vector<Entry> &entries()
{
    static const std::vector<Entry> out{
        {{"PETG", "PET", "PCTG", "COPE"}, 80., 1650., 6.5e-5, 31.3, 1270., 1300., 0.20, 0.45, 80, 235, 0.0, 1.00, 1.00, 1.00, {3.64, 2.65, 0.72}, {1.50, 1.06, 0.19}, -0.028},
        {{"PLA", "PVA", "PVB", "BVOH", "PHA", "PCL"}, 60., 2160., 8.5e-5, 35.0, 1240., 1600., 0.18, 0.45, 55, 215, 0.5, 1.62, 1.14, 0.99, {3.24, 2.17, 0.98}, {1.36, 0.88, 0.34}, -0.039},
        {{"ABS", "SBS"}, 101., 2080., 9.0e-5, 29.7, 1040., 1400., 0.18, 0.45, 100, 250, 0.0, 0.52, 0.93, 0.99, {9.21, 7.59, 3.14}, {4.06, 3.33, 1.32}, -0.018},
        {{"ASA"}, 100., 2120., 9.5e-5, 31.0, 1050., 1400., 0.18, 0.45, 100, 255, 0.0, 0.49, 0.95, 0.95, {9.08, 7.39, 2.89}, {4.00, 3.24, 1.21}, -0.020},
        {{"HIPS", "PS"}, 95., 1800., 8.0e-5, 20.0, 1040., 1400., 0.18, 0.45, 100, 240, 0.0, 0.53, 0.98, 1.07, {5.64, 4.48, 1.60}, {2.44, 1.92, 0.62}, -0.026},
        {{"PC"}, 112., 2255., 7.0e-5, 25.2, 1190., 1250., 0.20, 0.45, 105, 270, 0.0, 0.65, 0.90, 1.00, {9.62, 8.15, 3.66}, {4.24, 3.57, 1.55}, -0.013},
        {{"PA", "PPA"}, 95., 2300., 10.0e-5, 23.0, 1140., 1700., 0.25, 0.35, 80, 265, 0.0, 1.02, 0.91, 0.95, {9.13, 7.15, 2.27}, {4.02, 3.13, 0.93}, -0.014},
        {{"PP"}, 95., 650., 14.0e-5, 18.0, 900., 1900., 0.20, 0.35, 80, 230, 0.2, 0.56, 0.90, 1.21, {14.90, 12.46, 5.45}, {6.46, 5.36, 2.21}, -0.013},
        {{"PE"}, 105., 800., 17.0e-5, 15.0, 950., 2100., 0.35, 0.30, 80, 220, 0.0, 0.57, 0.71, 1.03, {20.60, 17.88, 8.98}, {9.06, 7.83, 3.83}, -0.009},
        {{"POM"}, 120., 2500., 12.0e-5, 30.0, 1410., 1470., 0.25, 0.35, 110, 225, 0.0, 0.40, 0.72, 1.69, {14.60, 12.48, 5.88}, {6.47, 5.51, 2.55}, -0.011},
        {{"TPU", "TPE", "TPS", "FLEX", "EVA"}, 80., 60., 15.0e-5, 6.4, 1220., 1700., 0.20, 0.30, 45, 225, 0.3, 1.04, 0.98, 1.23, {10.54, 7.71, 0.00}, {1.15, 0.00, 0.00}, -0.016},
        {{"PEI", "PES", "PSU", "PPSU", "PI"}, 200., 2900., 5.5e-5, 45.0, 1270., 1200., 0.22, 0.45, 160, 380, 0.0, 0.89, 1.06, 0.70, {20.05, 18.73, 13.03}, {8.94, 8.35, 5.79}, -0.004},
        {{"PEEK", "PEKK"}, 200., 3500., 5.5e-5, 45.0, 1300., 1340., 0.25, 0.35, 140, 410, 0.0, 0.09, 0.87, 0.67, {17.23, 16.42, 10.30}, {7.69, 7.32, 4.57}, -0.003},
        {{"PPS"}, 130., 3000., 5.0e-5, 35.0, 1350., 1100., 0.25, 0.35, 110, 320, 0.0, 0.44, 0.76, 0.89, {7.65, 6.71, 3.38}, {3.36, 2.94, 1.44}, -0.008},
    };
    return out;
}

// Fibres lie along the lines and keep the plastic from shrinking in the layer.
constexpr double FILLED_EXPANSION = 0.45;

} // namespace

double StressMaterial::severity() const { return modulus * expansion * relaxed * (solid - 24.) / weld; }

StressMaterial stress_material(const std::string &filament_type)
{
    std::vector<std::string> words(1);
    for (char c : filament_type)
        if (std::isalnum(static_cast<unsigned char>(c)))
            words.back().push_back(char(std::toupper(static_cast<unsigned char>(c))));
        else if (!words.back().empty())
            words.emplace_back();

    const Entry *found = nullptr;
    size_t       best  = 0;
    bool         filled = false;
    for (const std::string &word : words) {
        filled |= boost::ends_with(word, "CF") || boost::ends_with(word, "GF");
        if (found == nullptr)
            // The longest name wins: PETG is no PE.
            for (const Entry &entry : entries())
                for (const std::string &name : entry.names)
                    if (name.size() > best && boost::starts_with(word, name))
                        found = &entry, best = name.size();
    }
    StressMaterial out;
    if (found != nullptr) {
        const Entry &e = *found;
        out.solid = e.solid, out.modulus = e.modulus, out.expansion = e.expansion, out.weld = e.weld;
        out.density = e.density, out.heat = e.heat, out.conduction = e.conduction, out.relaxed = e.relaxed;
        out.bed = e.bed, out.nozzle = e.nozzle, out.min_fan = e.min_fan;
        out.fan_tension = e.fan_tension, out.fan_bond = e.fan_bond, out.nozzle_bond = e.nozzle_bond;
        out.lift = filled ? e.lift_filled : e.lift, out.lift_room = e.lift_room;
    }
    if (filled)
        out.expansion *= FILLED_EXPANSION;
    out.fitted = !filled && found == &entries().front();
    return out;
}

StressMaterial stress_material(const PrintConfig &config, const std::vector<unsigned int> &filaments)
{
    StressMaterial out;
    double         min_fan = 0.;
    for (size_t i = 0; i < filaments.size(); ++i) {
        const StressMaterial material = stress_material(config.filament_type.get_at(filaments[i]));
        min_fan = std::max(min_fan, material.min_fan);
        if (i == 0 || material.severity() > out.severity())
            out = material;
    }
    out.min_fan = min_fan;
    return out;
}

}} // namespace Slic3r::Bluewhale
