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
};

} // namespace engine
