#pragma once

#include <functional>
#include <string>

#include "libslic3r/Config.hpp"

namespace Slic3r { namespace Bluewhale {

// Defines the settings of this module. `add` is PrintConfigDef::add().
void define_stress_options(const std::function<ConfigOptionDef*(const std::string &key, ConfigOptionType type)> &add);

}} // namespace Slic3r::Bluewhale
