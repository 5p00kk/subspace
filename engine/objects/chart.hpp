#pragma once

#include "engine/core/geometry.hpp"

#include <glm/glm.hpp>

namespace engine
{

// The coordinates in which plants are made. Straight lines are straight in them, so that flat
// triangles do for both geometries.
//
// In flat space they are ordinary positions. In hyperbolic space they are the Klein model, a
// ball that holds all of space, made as big as unitsPerRadius(). Near its middle it is almost
// like flat space. Farther out things look smaller and smaller in it, most of all in the
// direction away from the middle.
class Chart
{
public:
    explicit Chart(Geometry geometry);

    Geometry geometry() const;

    // Where a movement brings the origin.
    glm::vec3 position(const glm::dmat4& movement) const;

    // How a movement turns things: what becomes of the directions right, up and back. As seen
    // by somebody who got there without turning.
    glm::dmat3 turned(const glm::dmat4& movement) const;

    // A short step at a place, from true size to how it looks in these coordinates, and back.
    glm::vec3 shrink(const glm::vec3& place, const glm::vec3& step) const;
    glm::vec3 grow(const glm::vec3& place, const glm::vec3& step) const;

    // The normal of a surface there. Slanted surfaces lean the other way than steps do.
    glm::vec3 normal(const glm::vec3& place, const glm::vec3& trueNormal) const;

    // How far a place is from the middle, in units.
    float distance(const glm::vec3& place) const;

private:
    Geometry ownGeometry;
    float size;  // of the ball
};

} // namespace engine
