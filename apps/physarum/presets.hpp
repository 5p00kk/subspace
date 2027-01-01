#pragma once

#include "engine/objects/physarum.hpp"
#include "engine/rendering/physarum_lab.hpp"

#include <vector>

// Rules that were found by trying many of them, and that make something worth looking at.
struct Preset
{
    const char* name;
    int width;  // in cells, as the same rules look finer with more of them
    engine::PhysarumRules rules;
};
const std::vector<Preset>& presets();

struct NamedColor
{
    const char* name;
    engine::MoldColor color;
};
const std::vector<NamedColor>& moldColors();
