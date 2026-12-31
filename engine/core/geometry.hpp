#pragma once

#include <glm/glm.hpp>

namespace engine
{

// Everything that differs between flat and curved space lives behind these functions.
//
// Points are 4D vectors in both spaces:
//   Flat:       (x, y, z, 1)
//   Hyperbolic: on the hyperboloid x^2 + y^2 + z^2 - w^2 = -1, with w > 0
// Movements are 4x4 matrices in both. Doubles are used because hyperbolic
// coordinates grow exponentially with distance.
enum class Geometry
{
    Flat,
    Hyperbolic
};

// The floor is made of square tiles this many units across.
constexpr double tileSize = 6.0;

// Hyperbolic space has a natural length, its curvature radius. This converts our
// units into it, chosen so that exactly five square floor tiles fit around a corner.
double radiiPerUnit();

// How many units shaders have to count as 1: their coordinates in hyperbolic space are in
// curvature radii. It is 1 in flat space.
float unitsPerRadius(Geometry geometry);

// Slide by "step" (in units) along a straight line.
glm::dmat4 translation(Geometry geometry, const glm::dvec3& step);

// How to get from the origin to something that stands on the floor or floats above it: along
// the floor first, and then straight up.
glm::dmat4 placeOnFloor(Geometry geometry, const glm::dvec3& position);

// The point reached by going "offset" from the origin in a straight line, and the reverse.
glm::dvec4 pointAt(Geometry geometry, const glm::dvec3& offset);
glm::dvec3 offsetOf(Geometry geometry, const glm::dvec4& point);

// Exact inverse of a movement; much more accurate than a general matrix inverse.
glm::dmat4 inverseMovement(Geometry geometry, const glm::dmat4& movement);

// Removes accumulated rounding error so the matrix is a true movement again.
glm::dmat4 straighten(Geometry geometry, const glm::dmat4& movement);

} // namespace engine
