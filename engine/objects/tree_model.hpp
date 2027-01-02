#pragma once

#include "engine/core/mesh_data.hpp"
#include "engine/objects/line_drawing.hpp"
#include "engine/objects/mold.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// What u and v of a tree's vertices mean:
// Bark:   u is 10 or more, and (u - 10, v) runs around and along the branch.
// Leaves: u goes from 0 at the stem to 1 at the tip, and v from -1 to 1 across, plus
//         4 times a random whole number that gives each leaf its own shade.
// A terminal has u of 20 or more, see terminal.cpp.

enum class TreeStyle
{
    Healthy,
    Gloomy  // twisted and weeping, and nearly bare
};

// What it is. In the dark look each kind has its own brightness, see RenderSettings.
enum class TreeKind
{
    Plant,
    Terminal,
    Cord
};

struct TreeModel
{
    MeshData mesh;               // sorted for rays
    std::vector<RayNode> nodes;  // the first one holds the whole tree
    glm::vec3 crownCenter{0.0f};
    float crownRadius = 1.0f;

    // A plant as the glitch look shows it. Only made by growPlant().
    LineDrawing drawing = {};

    // A tree of mold has only this. Only drawn in the dark look, and rays do not see it.
    Mold mold = {};
    TreeKind kind = TreeKind::Plant;
    float moldLight = 1.0f;  // how much light that throws on what is around it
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
    int model;            // from 0 to treeModelCount - 1, or one of the scene's own
    glm::vec3 leafColor;  // linear light
};

} // namespace engine
