#pragma once

#include <glm/glm.hpp>

namespace engine
{

// Shared by both renderers so their pictures line up.
constexpr float verticalFieldOfView = glm::radians(60.0f);
constexpr glm::vec3 skyColor(0.08f, 0.10f, 0.16f);  // simple look only

// Towards the sun, in the pretty look: low, and ahead of the start position.
const glm::vec3 sunDirection = glm::normalize(glm::vec3(-0.30f, 0.19f, -1.0f));

} // namespace engine
