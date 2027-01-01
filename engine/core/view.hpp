#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Shared by everything that draws, so that the pictures line up.
constexpr float verticalFieldOfView = glm::radians(60.0f);
const float tanHalfView = glm::tan(0.5f * verticalFieldOfView);

// How big a pixel is at distance 1.
inline float pixelSize(int height)
{
    return 2.0f * tanHalfView / static_cast<float>(height);
}

constexpr glm::vec3 skyColor(0.08f, 0.10f, 0.16f);  // simple look only

// Towards the main light of a look: a low sun, ahead of the start position, or lamps above.
glm::vec3 lightDirection(Look look);

// Where the camera is, and what it sees the world's directions as.
struct ViewInWorld
{
    glm::mat4 worldFromCamera{1.0f};
    glm::vec4 sun{0.0f, 1.0f, 0.0f, 0.0f};  // in the world: a direction, or a point at infinity in hyperbolic space
    glm::vec3 cameraSun{0.0f, 1.0f, 0.0f};
    glm::vec3 cameraUp{0.0f, 1.0f, 0.0f};
    glm::vec3 eyePlace{0.0f};  // where the camera is, in units, as far and in the direction as in the real space
};
ViewInWorld viewInWorld(Geometry geometry, const glm::dmat4& view, Look look);

} // namespace engine
