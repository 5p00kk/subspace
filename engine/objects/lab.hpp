#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/tree_model.hpp"

#include <vector>

namespace engine
{

// The lab look has a level floor, and a planter in the middle. Plants there start this high
// above the floor.
constexpr float labPlanterTop = 0.35f;  // units; must match lab_size.glsl

// The lab in hyperbolic space. There is no big room with four walls there: they would never
// meet. But one with ten walls can have a right angle in every corner. The colour of a vertex
// holds the part it belongs to and its number, see curved_lab.glsl.
std::vector<Vertex> makeCurvedLab();

// How far the door is from the middle of the lab, straight ahead of where we start, in units.
float labDoorDistance(Geometry geometry);

// Keeps us inside the walls, and out of the planter. In both labs. With the door open, from 0 to 1, we can go a little way into it;
// that is only for the flat one.
void stayInLab(Camera& camera, float doorOpen = 0.0f);

// Whether we are near the door of the flat lab, and whether we have gone through it.
bool isNearLabDoor(const Camera& camera);
bool isThroughLabDoor(const Camera& camera);

// Someone who has just come in through it.
Camera enteringLab();

// Whether we look at the light switch beside the door, from close by. In both labs.
bool aimsAtSwitch(const Camera& camera);

// A cord of mold for the dark look, that hangs down from high above. Its position is the place
// on the floor below it. It turns the light on again, if you like.
TreeModel makeCord();
bool aimsAtCord(const Camera& camera, const Tree& cord);

} // namespace engine
