#pragma once

#include "engine/core/look.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Shared by both renderers so their pictures line up.
constexpr float verticalFieldOfView = glm::radians(60.0f);
constexpr glm::vec3 skyColor(0.08f, 0.10f, 0.16f);  // simple look only

// Towards the sun, in the pretty look: low, and ahead of the start position.
const glm::vec3 sunDirection = glm::normalize(glm::vec3(-0.30f, 0.19f, -1.0f));

// Towards the main light of a look. The lamps of the lab hang from the ceiling.
inline glm::vec3 lightDirection(Look look)
{
    return look == Look::Lab || look == Look::Dark ? glm::normalize(glm::vec3(0.16f, 1.0f, 0.10f)) : sunDirection;
}

} // namespace engine
