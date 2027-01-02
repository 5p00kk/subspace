#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

namespace engine
{

// A small desk where a slime mold grows in a glass dish, and a camera on a stand looks down at it. It faces along z, and its
// foot is at the origin. The u of each vertex is its kind of surface, see physarum_desk.frag.
MeshData makeMoldDesk();

// The large desk below the computer of makeCleanTerminal(), in the same frame as that. Next to the computer is room for the radio, and
// under it is a machine where the cords end. "computerDeskMiddle" and "computerDeskHalf" are its outline along x and z.
MeshData makeComputerDesk();
constexpr glm::vec2 computerDeskMiddle(0.20f, 0.08f);
constexpr glm::vec2 computerDeskHalf(0.96f, 0.50f);

// A small radio with a display, drawn with the same shader. It faces along z, and the middle of its foot is at the origin.
MeshData makeMoldRadio();
glm::vec3 moldRadioFront();          // the middle of that
glm::mat4 moldRadioOnDesk();         // from its frame to that of the large desk

// What is made of glass, to be drawn after everything else.
MeshData makeMoldDeskGlass();

// Yellow cords over the floor, from the desk to the computer of makeCleanTerminal(), and their soft shadows, to be drawn after the
// floor. In the world, as these take both of them there.
MeshData makeMoldCords(const glm::mat4& desk, const glm::mat4& computer);
MeshData makeMoldCordShadows(const glm::mat4& desk, const glm::mat4& computer);

} // namespace engine
