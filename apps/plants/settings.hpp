#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "plants.hpp"
#include "shared/program.hpp"

#include <iterator>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
// The coloured keys of the computer lead to them in this order, see aimsAtKey().
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle, engine::Look::Moon, engine::Look::Mountain, engine::Look::Glitch};
constexpr const char* placeNames[] = {"SZK Labs", "Ar-Rub' al-Khali", "Cuauhtla", "Nibiru", "Khaba", "Glitch"};
constexpr const char* placeKeys[] = {"lab", "beach", "jungle", "moon", "mountain", "glitch"};  // in the files of photos, so these never change
constexpr int placeCount = static_cast<int>(std::size(placeLooks));
constexpr int labPlace = 0;
constexpr int glitchPlace = 5;  // has no key of its own: the one of the lab leads there, if we are in the lab

// How far F goes, in units. The same in both spaces, so that it stays the same plant.
struct StepLength
{
    float units = 1.0f;
    bool fit = true;  // the next plant chooses one that fits; after that it stays the same
};

enum class Room
{
    Corridor,
    Plants,
    Physarum
};

// What the menu can change besides the rules of the plant.
struct Settings : CommonSettings
{
    Room room = Room::Corridor;
    int place = 0;  // of a tree, see placeLooks
    Growth growth = Growth::Tree;
    engine::Space space = engine::Space::Flat;  // or hyperbolic; for trees
    bool showTerminal = true;
    StepLength step;                            // for trees
};
