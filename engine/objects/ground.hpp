#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// The gentle dunes of the pretty look. The simple look stays flat.

// Height of the sand in units, at a distance along x and z from the middle.
float groundHeight(float x, float z);

// A map of the ground for the shaders. It covers "reach" units to each side of the
// middle; the ground is level beyond that.
struct GroundMap
{
    int size = 0;
    float reach = 0.0f;
    std::vector<glm::vec3> cells;  // height, slope along x, slope along z
};

GroundMap makeGroundMap();

} // namespace engine
