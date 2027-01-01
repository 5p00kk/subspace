#include "engine/core/view.hpp"

namespace engine
{

glm::vec3 lightDirection(Look look)
{
    if (look == Look::Moon)
    {
        return glm::normalize(glm::vec3(-0.34f, 0.17f, -1.0f));  // low, for long shadows
    }
    if (look == Look::Mountain)
    {
        return glm::normalize(glm::vec3(-0.34f, 0.46f, -1.0f));  // it came up a while ago
    }
    return glm::normalize(isRoom(look) ? glm::vec3(0.16f, 1.0f, 0.10f) : glm::vec3(-0.30f, 0.19f, -1.0f));
}

ViewInWorld viewInWorld(Geometry geometry, const glm::dmat4& view, Look look)
{
    // In hyperbolic space "infinitely far away" is a point with x^2 + y^2 + z^2 = w^2.
    const glm::dvec4 sun(glm::dvec3(lightDirection(look)), geometry == Geometry::Hyperbolic ? 1.0 : 0.0);
    ViewInWorld result;
    result.worldFromCamera = glm::mat4(inverseMovement(geometry, view));
    result.sun = glm::vec4(sun);
    result.cameraSun = glm::vec3(glm::normalize(glm::dvec3(view * sun)));
    result.cameraUp = glm::vec3(glm::normalize(glm::dvec3(view * glm::dvec4(0.0, 1.0, 0.0, 0.0))));
    return result;
}

} // namespace engine
