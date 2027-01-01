#pragma once

#include "engine/core/camera.hpp"

#include <glm/glm.hpp>

namespace engine
{

// A velvet curtain with a gap in the middle, big enough for a door. It glows red in the
// dark, and behind it is nothing at all. Its front faces along z before it is turned.
struct Curtain
{
    glm::vec3 position{0.0f};  // of the foot of the gap, in units
    float yaw = 0.0f;          // radians
    float open = 0.0f;         // half of the gap's width, in units
    float light = 1.0f;        // how much it glows, from 0 to 1
};

// Where our eye is from there, in units: to its right, up from its foot, and before it.
glm::vec3 eyeBefore(const Curtain& curtain, const Camera& camera);

// Someone who stands so far before it, and looks away from it.
Camera leavingCurtain(const Curtain& curtain, Geometry geometry, double distance);

} // namespace engine
