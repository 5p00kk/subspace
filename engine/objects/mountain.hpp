#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// How far from the middle we can go in the mountain look, in units. The edge comes soon after that.
constexpr float mountainReach = 16.5f;

// The mandala in the middle, and the round court of stone around it. Both are level.
constexpr float mandalaRadius = 5.76f;
constexpr float courtRadius = 10.0f;

// The top of a mountain: a level court, drifts of snow around it, and then a steep way down into
// the clouds. Height in units, at a distance along x and z from the middle.
float mountainGround(float x, float z);

// What keeps us away: how far, around a place on the ground.
struct MountainObstacle
{
    glm::vec2 middle;
    float room;
};
const std::vector<MountainObstacle>& mountainObstacles();

struct MountainMeshes
{
    MeshData land;    // around the middle; v is how open a place is, from 0 to 1
    MeshData things;  // piles of stones and boulders; v is the same
    MeshData curvedThings;  // the same for hyperbolic space, where they would get wider otherwise
    MeshData peaks;   // other mountains, far away above the clouds
};

// Takes a second or two.
MountainMeshes makeMountainMeshes();

// The tops of a sea of clouds, from 0 to 1. Repeats in both directions.
constexpr int cloudMapSize = 1024;
std::vector<float> makeCloudMap();

} // namespace engine
