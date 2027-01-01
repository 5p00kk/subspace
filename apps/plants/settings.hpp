#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "plants.hpp"
#include "shared/program.hpp"

#include <iterator>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle, engine::Look::Cave, engine::Look::Moon};
constexpr const char* placeNames[] = {"SZK Labs", "Ar-Rub' al-Khali", "Cuauhtla", "Cave", "Nibiru"};
constexpr const char* placeKeys[] = {"lab", "beach", "jungle", "cave", "moon"};  // in the files of photos, so these never change
constexpr int placeCount = static_cast<int>(std::size(placeLooks));
constexpr int labPlace = 0;

// Where the coloured keys of the computer lead, see aimsAtKey(). The cave is only in the menu for now.
constexpr int keyPlaces[] = {labPlace, 1, 2, 4};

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
