#pragma once

#include "engine/core/mesh_data.hpp"
#include "engine/objects/arm.hpp"

namespace engine
{

// Hand and wrist, up to a little way into the sleeve. u is the finger a vertex belongs to.
MeshData makeSkin(const Arm& arm);

// The sleeve around the forearm. u is the angle around the arm, and v how far it is from the
// cuff.
MeshData makeSleeve(const Arm& arm);

// The same for a space suit: a metal ring, and then thick soft cloth in rolls.
MeshData makeSuitSleeve(const Arm& arm);

} // namespace engine
