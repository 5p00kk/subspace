#include "engine/objects/chart.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

Chart::Chart(Geometry geometry)
    : ownGeometry(geometry),
      size(unitsPerRadius(geometry))
{
}

Geometry Chart::geometry() const
{
    return ownGeometry;
}

glm::vec3 Chart::position(const glm::dmat4& movement) const
{
    return glm::vec3(glm::dvec3(movement[3]) / movement[3].w * static_cast<double>(size));
}

glm::dmat3 Chart::turned(const glm::dmat4& movement) const
{
    // Undo the straight way there, and only the turning is left.
    const glm::dmat4 there = translation(ownGeometry, offsetOf(ownGeometry, movement[3]));
    return glm::dmat3(inverseMovement(ownGeometry, there) * movement);
}

// 1 in the middle of the ball, and 0 at its edge.
static float narrowness(const glm::vec3& place, float size)
{
    const glm::dvec3 part = glm::dvec3(place) / static_cast<double>(size);
    return static_cast<float>(std::sqrt(std::max(1.0 - glm::dot(part, part), 1e-9)));
}

// Makes a step "across" times as long, and "outwards" times in the direction away from the middle.
static glm::vec3 stretch(const glm::vec3& place, const glm::vec3& step, float across, float outwards)
{
    const float squared = glm::dot(place, place);
    const glm::vec3 out = squared > 1e-12f ? place * (glm::dot(place, step) / squared) : glm::vec3(0.0f);
    return across * (step - out) + outwards * out;
}

glm::vec3 Chart::shrink(const glm::vec3& place, const glm::vec3& step) const
{
    if (ownGeometry == Geometry::Flat)
    {
        return step;
    }
    const float narrow = narrowness(place, size);
    return stretch(place, step, narrow, narrow * narrow);
}

glm::vec3 Chart::grow(const glm::vec3& place, const glm::vec3& step) const
{
    if (ownGeometry == Geometry::Flat)
    {
        return step;
    }
    const float narrow = narrowness(place, size);
    return stretch(place, step, 1.0f / narrow, 1.0f / (narrow * narrow));
}

glm::vec3 Chart::normal(const glm::vec3& place, const glm::vec3& trueNormal) const
{
    return ownGeometry == Geometry::Flat ? trueNormal : glm::normalize(grow(place, trueNormal));
}

float Chart::distance(const glm::vec3& place) const
{
    const float length = glm::length(place);
    return ownGeometry == Geometry::Flat ? length : size * std::atanh(std::min(length / size, 0.9999999f));
}

} // namespace engine
