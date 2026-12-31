#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// The rocks of the jungle look.
struct Rock
{
    glm::vec3 position;  // of its middle at the ground
    MeshData mesh;       // around that, in units
};

// Always the same ones, spread around a clearing in the middle.
std::vector<Rock> makeRocks();

} // namespace engine
