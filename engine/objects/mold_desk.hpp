#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

namespace engine
{

// A small desk where a slime mold grows in a glass dish, and a camera on a stand looks down at it. It faces along z, and its
// foot is at the origin. The u of each vertex is its kind of surface, see physarum_desk.frag.
MeshData makeMoldDesk();

// What is made of glass, to be drawn after everything else.
MeshData makeMoldDeskGlass();

// Yellow cords over the floor, from the desk to the computer of makeCleanTerminal(), and their soft shadows, to be drawn after the
// floor. In the world, as these take both of them there.
MeshData makeMoldCords(const glm::mat4& desk, const glm::mat4& computer);
MeshData makeMoldCordShadows(const glm::mat4& desk, const glm::mat4& computer);

} // namespace engine
