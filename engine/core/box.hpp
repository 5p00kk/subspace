#pragma once

#include <glm/glm.hpp>

#include <array>

namespace engine
{

// Faces are always listed in this order: +X, -X, +Y, -Y, +Z, -Z.
struct Box
{
    glm::vec3 center;
    glm::vec3 size;
    std::array<glm::vec3, 6> faceColors;
};

} // namespace engine
