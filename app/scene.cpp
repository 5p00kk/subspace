#include "scene.hpp"

#include "engine/objects/ground.hpp"

#include <glm/gtc/constants.hpp>

#include <cmath>

using namespace engine;

static const float ringRadius = 8.0f;

// Eight places around the middle. Half a step of offset leaves a gap to look through
// from the start position.
static glm::vec3 ringPlace(int index)
{
    const float angle = (static_cast<float>(index) + 0.5f) * glm::quarter_pi<float>();
    return {ringRadius * std::sin(angle), 0.0f, ringRadius * std::cos(angle)};
}

static Box makePillar(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color)
{
    // A little fixed shading so the edges stay visible without real lighting.
    return {center, size,
            {color * 0.85f, color * 0.70f, color, color * 0.40f, color * 0.95f, color * 0.60f}};
}

static std::vector<Box> makeBoxes()
{
    std::vector<Box> boxes;

    // The cube, right in the eye of the whirlpool.
    boxes.push_back({{0.0f, 0.5f, 0.0f},
                     {1.0f, 1.0f, 1.0f},
                     {{{0.90f, 0.30f, 0.25f},     // red
                       {0.95f, 0.60f, 0.20f},     // orange
                       {0.95f, 0.90f, 0.80f},     // cream
                       {0.60f, 0.35f, 0.75f},     // purple
                       {0.25f, 0.55f, 0.90f},     // blue
                       {0.30f, 0.75f, 0.45f}}}}); // green

    // A ring of pillars, each a different colour so you can tell which one you see.
    const glm::vec3 colors[] = {
        {0.95f, 0.35f, 0.35f}, {0.95f, 0.65f, 0.25f}, {0.90f, 0.90f, 0.35f}, {0.40f, 0.85f, 0.45f},
        {0.35f, 0.85f, 0.85f}, {0.40f, 0.55f, 0.95f}, {0.70f, 0.45f, 0.95f}, {0.95f, 0.50f, 0.80f},
    };
    const glm::vec3 pillarSize(0.7f, 3.0f, 0.7f);
    for (int i = 0; i < 8; ++i)
    {
        const glm::vec3 center = ringPlace(i) + glm::vec3(0.0f, pillarSize.y * 0.5f, 0.0f);
        boxes.push_back(makePillar(center, pillarSize, colors[i]));
    }
    return boxes;
}

static std::vector<Tree> makeTrees()
{
    // Each tree has its own leaf colour, so you can tell which one you see.
    const glm::vec3 green(0.085f, 0.165f, 0.030f);
    const glm::vec3 colors[] = {
        {0.360f, 0.050f, 0.028f},  // red
        {0.420f, 0.150f, 0.022f},  // orange
        {0.400f, 0.290f, 0.035f},  // yellow
        {0.150f, 0.230f, 0.035f},  // light green
        {0.050f, 0.150f, 0.060f},  // blue-green
        {0.105f, 0.150f, 0.075f},  // olive
        {0.260f, 0.070f, 0.120f},  // plum
        {0.480f, 0.200f, 0.230f},  // blossom
    };

    std::vector<Tree> trees = {{{0.0f, 0.0f, 0.0f}, 0.4f, 0.62f, 1, green}};
    for (int i = 0; i < 8; ++i)
    {
        const float yaw = 2.4f * static_cast<float>(i);
        const float scale = 0.92f + 0.06f * static_cast<float>((i * 5) % 4);
        trees.push_back({ringPlace(i), yaw, scale, i % treeModelCount, colors[i]});
    }
    for (Tree& tree : trees)
    {
        // A little deeper than the surface, so no root hangs in the air on a slope.
        tree.position.y = groundHeight(tree.position.x, tree.position.z) - 0.08f;
    }
    return trees;
}

Scene makeScene()
{
    return {makeBoxes(), makeTrees()};
}
