#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "plants.hpp"
#include "shared/program.hpp"

#include <iterator>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle, engine::Look::Cave, engine::Look::Moon};
constexpr const char* placeNames[] = {"lab", "beach", "jungle", "cave", "moon"};
constexpr int placeCount = static_cast<int>(std::size(placeLooks));
constexpr int labPlace = 0;

// Where the violet key leads. It leaves out the cave for now, which is only in the menu.
constexpr int placeAfter(int place)
{
    const int next = (place + 1) % placeCount;
    return placeLooks[next] == engine::Look::Cave ? (next + 1) % placeCount : next;
}

// How far F goes, in units. The same in both spaces, so that it stays the same plant.
struct StepLength
{
    float units = 1.0f;
    bool fit = true;  // the next plant chooses one that fits; after that it stays the same
};

// What the menu can change besides the rules of the plant.
struct Settings : CommonSettings
{
    int place = 0;  // of a tree, see placeLooks
    Growth growth = Growth::Tree;
    engine::Space space = engine::Space::Flat;  // or hyperbolic; for trees
    bool showTerminal = true;
    StepLength step;                            // for trees
};
