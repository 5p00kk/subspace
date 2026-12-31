#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace engine
{

// One corner of a triangle. Shaders read this as two vec4s, so keep the layout.
struct MeshVertex
{
    glm::vec3 position;
    float v = 0.0f;
    glm::vec3 normal;
    float u = 0.0f;
};
static_assert(sizeof(MeshVertex) == 8 * sizeof(float));
// Every object decides for itself what u and v mean.

// Which bones a vertex follows when the mesh bends, and how much. The weights add up to 1.
struct BoneWeights
{
    std::array<std::uint8_t, 4> bones{};
    std::array<float, 4> weights{};
};

// The shape of an object, whatever it was made from. Made once; what moves later is
// where it stands and how its bones are turned, not this.
struct MeshData
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> triangles;  // three vertices each; empty if they simply follow each other
    std::vector<BoneWeights> bones;        // one per vertex, or empty if it never bends
};

// How far a point is from a surface: negative inside. Never more than the true distance.
using Shape = std::function<float(const glm::vec3&)>;

// Turns a formula into triangles, about "detail" wide. Only looks inside the box, and the
// surface stays open where it leaves that.
MeshData meshFromShape(const Shape& shape, const glm::vec3& low, const glm::vec3& high, float detail);

// A box in the bounding volume hierarchy: boxes within boxes that let a ray skip nearly
// all triangles. The children of a node are next to each other.
struct RayNode
{
    glm::vec3 low;
    float first = 0.0f;  // first triangle, or the first of the two child nodes
    glm::vec3 high;
    float count = 0.0f;  // number of triangles, at most 3, or 0 if this node has children
};

// Prepares a mesh for being searched by rays, and puts its triangles in the order that the
// nodes refer to. The first node holds the whole mesh. Vertices are no longer shared after this.
std::vector<RayNode> sortForRays(MeshData& mesh);

} // namespace engine
