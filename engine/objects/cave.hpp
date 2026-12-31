#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// The cave look: a dark cave with a hole in its roof. The evening sun falls through that onto the
// middle of the floor. There are no walls: farther in it is simply too dark to see anything but
// little blue lights.

// How far from the middle we can walk, in units. Beyond that it is dark.
constexpr float caveReach = 9.0f;

// Nothing farther from the middle than this can be seen, so there is nothing.
constexpr float caveEnd = 21.0f;

// Towards the sun, along the light that falls through the hole.
glm::vec3 caveSun();

// Height of its floor in units, at a distance along x and z from the middle.
float caveGround(float x, float z);

// Everything here is in flat coordinates, and project.glsl puts it into its space. Only the hole
// is in another place in each space, because light has to come through it in straight lines.

// The ceiling, stalactites, stalagmites, and the plants that hang from the edge of the hole. For
// leaves u and v are those of trees. Rock has a u of 11, and v is how much light gets there.
MeshData makeCave(Geometry geometry);

// What the shaders need to draw the light that falls in, as a square picture. The first number is
// how far outside the edge of the hole a place is, in units; the picture covers "reach" units to
// each side of the hole's middle. The second is noise that repeats, for the rays.
struct CaveMap
{
    int size = 0;
    float reach = 0.0f;
    std::vector<glm::vec2> cells;
};
CaveMap makeCaveMap();

// Random numbers from 0 to 1 in a cube with this many along each side, for the pattern of the rock.
constexpr int caveNoiseSize = 32;
std::vector<float> makeCaveNoise();

// The little lights. Every four-cornered patch has its middle as the position. The normal holds
// the corner, from -1 to 1, and when it twinkles; v is its size.
MeshData makeCaveLights(Geometry geometry);

} // namespace engine
