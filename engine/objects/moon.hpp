#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// How far from the middle we can go in the moon look, in units.
constexpr float moonReach = 30.0f;

// The ground of the moon look: gray plains full of craters. Height in units, at a distance along
// x and z from the middle. Craters narrower than about a unit are only painted on, see moon.glsl.
float moonGround(float x, float z);

// The same, with the mountains beyond the plain.
constexpr float moonLandReach = 95.0f;
float moonLandHeight(float x, float z);

// A fairy chimney, like those in Cappadocia: a tower of soft stone that wore away everywhere but
// below the hard boulder on its top. Or only such a boulder, if it has no height.
struct MoonStone
{
    glm::vec2 middle;
    float height;  // without the boulder
    float foot;    // radii
    float neck;
    float cap;
    int seed;
    bool windows = false;  // somebody lived in it
};
const std::vector<MoonStone>& moonStones();

// The height of the ground below it.
float groundBelow(const MoonStone& stone);

// How far its middle keeps us away.
float roomFor(const MoonStone& stone);

// In units, around its middle on the ground. For these, v is how open a place is, from 0 to 1, and
// u how hard the stone is: 0 for the tower and 1 for the boulder.
// "detail" is about the size of a triangle.
MeshData makeMoonStone(const MoonStone& stone, float detail);

// Many small stones in one mesh, around the middle of the world.
MeshData makeMoonRubble();

// Adds a lot of simple towers that stand among the mountains, where we cannot go.
void addFarTowers(MeshData& mesh);

// All of the ground. v is how open a place is.
MeshData makeMoonLand();

// All of that, which takes a few seconds. The stones are in the same order as moonStones().
struct MoonMeshes
{
    MeshData land;
    MeshData rubble;  // with the far towers
    std::vector<MeshData> stones;
};
MoonMeshes makeMoonMeshes();

} // namespace engine
