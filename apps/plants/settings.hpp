#pragma once

#include "engine/core/look.hpp"
#include "plants.hpp"
#include "shared/program.hpp"

#include <iterator>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle};
constexpr int placeCount = static_cast<int>(std::size(placeLooks));

// What the menu can change besides the plant.
struct Settings : CommonSettings
{
    int place = 0;  // of a tree, see placeLooks
    Growth growth = Growth::Tree;
};
