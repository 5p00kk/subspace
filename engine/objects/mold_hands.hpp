#pragma once

#include "engine/objects/arm.hpp"
#include "engine/objects/mold.hpp"

namespace engine
{

// The weave is made this many times bigger than the arms, as thick as branches. Shrink it
// again to draw it.
constexpr float moldHandScale = 6.0f;

// Weaves an arm from threads, with berries on the fingertips. The same threads follow the arm
// however it is held. Adds to "mold".
void addMoldArm(const Arm& arm, bool left, Mold& mold);

} // namespace engine
