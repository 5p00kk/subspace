#pragma once

#include "engine/core/box.hpp"
#include "engine/objects/tree_model.hpp"

#include <vector>

namespace engine
{

// What stands on the floor. Tumbling space has a scene of its own.
struct Scene
{
    std::vector<Box> boxes;   // shown in the simple look; at most 16
    std::vector<Tree> trees;  // shown in the other looks; at most 16

    // Your own trees to choose from. If empty, the engine grows its usual ones. To have both,
    // add some made by growTree() next to those made by growPlant().
    std::vector<TreeModel> treeModels = {};
};

} // namespace engine
