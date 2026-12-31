#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/mesh.hpp"

#include <vector>

namespace engine
{

// Lines (GL_LINES) of one square floor tile, centred on the origin at y = 0.
// "marked" tints the two centre lines: red along x, blue along z.
std::vector<Vertex> makeFloorTile(Geometry geometry, bool marked);

// The same tile as a solid square, for the pretty look. Colours hold the position on
// the tile, from which the shader draws the lines.
std::vector<Vertex> makeSolidFloorTile(Geometry geometry);

// Where to put copies of the tile to cover the floor out to "radius" units.
// The first one is the tile at the origin.
std::vector<glm::dmat4> placeFloorTiles(Geometry geometry, double radius);

} // namespace engine
