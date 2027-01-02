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
        {{"PETG", "PET", "PCTG", "COPE"}, 80., 1650., 6.5e-5, 31.3, 1270., 1300., 0.20, 0.45, 80, 235, 0.0, 1.00, 1.00, 1.00, {3.26, 1.67, 0.37}, {1.31, 0.60, 0.01}, -0.031},
        {{"PLA", "PVA", "PVB", "BVOH", "PHA", "PCL"}, 60., 2160., 8.5e-5, 35.0, 1240., 1600., 0.18, 0.45, 55, 215, 0.5, 1.62, 1.14, 0.99, {2.91, 1.32, 0.74}, {1.19, 0.48, 0.22}, -0.038},
        {{"ABS", "SBS"}, 101., 2080., 9.0e-5, 29.7, 1040., 1400., 0.18, 0.45, 100, 250, 0.0, 0.52, 0.93, 0.99, {8.41, 5.77, 0.82}, {3.68, 2.50, 0.27}, -0.018},
        {{"ASA"}, 100., 2120., 9.5e-5, 31.0, 1050., 1400., 0.18, 0.45, 100, 255, 0.0, 0.49, 0.95, 0.95, {8.24, 5.52, 0.89}, {3.61, 2.39, 0.30}, -0.019},
        {{"HIPS", "PS"}, 95., 1800., 8.0e-5, 20.0, 1040., 1400., 0.18, 0.45, 100, 240, 0.0, 0.53, 0.98, 1.07, {5.12, 3.15, 0.56}, {2.19, 1.30, 0.14}, -0.025},
        {{"PC"}, 112., 2255., 7.0e-5, 25.2, 1190., 1250., 0.20, 0.45, 105, 270, 0.0, 0.65, 0.90, 1.00, {8.86, 6.96, 0.77}, {3.88, 3.03, 0.24}, -0.013},
        {{"PA", "PPA"}, 95., 2300., 10.0e-5, 23.0, 1140., 1700., 0.25, 0.35, 80, 265, 0.0, 1.02, 0.91, 0.95, {8.32, 5.33, 0.76}, {3.65, 2.30, 0.24}, -0.014},
        {{"PP"}, 95., 650., 14.0e-5, 18.0, 900., 1900., 0.20, 0.35, 80, 230, 0.2, 0.56, 0.90, 1.21, {13.82, 9.75, 0.96}, {5.94, 4.11, 0.16}, -0.014},
        {{"PE"}, 105., 800., 17.0e-5, 15.0, 950., 2100., 0.35, 0.30, 80, 220, 0.0, 0.57, 0.71, 1.03, {19.96, 15.08, 0.82}, {8.74, 6.55, 0.13}, -0.008},
        {{"POM"}, 120., 2500., 12.0e-5, 30.0, 1410., 1470., 0.25, 0.35, 110, 225, 0.0, 0.40, 0.72, 1.69, {13.95, 11.09, 1.20}, {6.17, 4.88, 0.43}, -0.011},
        {{"TPU", "TPE", "TPS", "FLEX", "EVA"}, 80., 60., 15.0e-5, 6.4, 1220., 1700., 0.20, 0.30, 45, 225, 0.3, 1.04, 0.98, 1.23, {8.71, 4.14, 0.00}, {0.00, 0.00, 0.00}, -0.020},
        {{"PEI", "PES", "PSU", "PPSU", "PI"}, 200., 2900., 5.5e-5, 45.0, 1270., 1200., 0.22, 0.45, 160, 380, 0.0, 0.89, 1.06, 0.70, {19.60, 18.07, 5.01}, {8.73, 8.04, 2.17}, -0.003},
        {{"PEEK", "PEKK"}, 200., 3500., 5.5e-5, 45.0, 1300., 1340., 0.25, 0.35, 140, 410, 0.0, 0.09, 0.87, 0.67, {17.33, 15.45, 3.35}, {7.73, 6.88, 1.44}, -0.003},
        {{"PPS"}, 130., 3000., 5.0e-5, 35.0, 1350., 1100., 0.25, 0.35, 110, 320, 0.0, 0.44, 0.76, 0.89, {7.13, 5.90, 0.52}, {3.12, 2.57, 0.14}, -0.009},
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
