#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "plants.hpp"
#include "shared/program.hpp"

#include <iterator>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle};
constexpr int placeCount = static_cast<int>(std::size(placeLooks));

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
    StepLength step;                            // for trees

    // The lab only exists in flat space. Going to the lab leaves hyperbolic space, and going to
    // hyperbolic space leaves the lab.
    void choosePlace(int newPlace)
    {
        place = newPlace;
        if (isRoom(placeLooks[place]))
        {
            space = engine::Space::Flat;
        }
    }

    void chooseSpace(engine::Space newSpace)
    {
        space = newSpace;
        if (space != engine::Space::Flat && isRoom(placeLooks[place]))
        {
            place = 1;  // the beach
        }
    }
};
