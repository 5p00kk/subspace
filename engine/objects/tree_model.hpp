#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// One corner of a triangle. Shaders read this as two vec4s, so keep the layout.
struct TreeVertex
{
    glm::vec3 position;
    float v = 0.0f;
    glm::vec3 normal;
    float u = 0.0f;
};
// Bark:   u is 10 or more, and (u - 10, v) runs around and along the branch.
// Leaves: u goes from 0 at the stem to 1 at the tip, and v from -1 to 1 across, plus
//         4 times a random whole number that gives each leaf its own shade.

enum class TreeStyle
{
    Healthy,
    Gloomy  // twisted and weeping, and nearly bare
};

// A box in the bounding volume hierarchy: a tree of boxes within boxes that lets a
// ray skip nearly all triangles. The children of a node are next to each other.
struct TreeNode
{
    glm::vec3 low;
    float first = 0.0f;  // first triangle, or the first of the two child nodes
    glm::vec3 high;
    float count = 0.0f;  // number of triangles, or 0 if this node has children
};

struct TreeModel
{
    std::vector<TreeVertex> vertices;  // three per triangle
    std::vector<TreeNode> nodes;       // the first one holds the whole tree
    glm::vec3 crownCenter{0.0f};
    float crownRadius = 1.0f;
};

// Grows a tree standing on the origin, about 4 units tall. The same seed always
// gives the same tree.
TreeModel growTree(unsigned seed, TreeStyle style);

// How many different trees there are to choose from, and their seeds.
constexpr int treeModelCount = 3;
constexpr unsigned treeSeed(int model)
{
    return static_cast<unsigned>(7 + 12 * model);
}

// A tree in a scene.
struct Tree
{
    glm::vec3 position;  // of the foot of the trunk; see groundHeight() for y
    float yaw;           // radians
    float scale;
    int model;            // from 0 to treeModelCount - 1
    glm::vec3 leafColor;  // linear light
};

} // namespace engine
