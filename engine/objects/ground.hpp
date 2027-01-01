#pragma once

#include "engine/core/look.hpp"
#include "engine/core/walker.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// Perlin noise: smooth bumps between about -0.7 and 0.7, one or so per unit of x and z.
float perlin(float x, float z, unsigned seed);

// The gentle dunes. Height of the sand in units, at a distance along x and z from the middle.
float groundHeight(float x, float z);

// What there is to walk on in a look: these dunes, craters, the top of a mountain, or a level floor.
GroundShape groundIn(Look look);

// A map of the ground for the shaders. It covers "reach" units to each side of the
// middle; the ground is level beyond that.
struct GroundMap
{
    int size = 0;
    float reach = 0.0f;
    std::vector<glm::vec3> cells;  // height, slope along x, slope along z
};

GroundMap makeGroundMap(Look look);

} // namespace engine
