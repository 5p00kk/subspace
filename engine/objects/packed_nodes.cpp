#include "engine/objects/packed_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

// What is in a node as one number: 4 * first triangle + number of triangles, or 4 * the
// pair of its children. A node holds at most three triangles, see mesh_data.hpp.
static std::uint32_t contentsOf(const RayNode& node, std::size_t firstTriangle, std::size_t firstPair)
{
    const std::size_t first = static_cast<std::size_t>(node.first);
    const std::size_t count = static_cast<std::size_t>(node.count);
    return static_cast<std::uint32_t>(count > 0 ? 4 * (firstTriangle + first) + count
                                                : 4 * (firstPair + (first - 1) / 2));
}

// Positions become whole numbers from 0 to 65535 across the tree. Boxes are rounded
// outwards, so that they never lose a leaf.
int packNodes(const TreeModel& model, std::size_t firstTriangle, std::vector<NodePair>& pairs)
{
    const std::size_t firstPair = pairs.size();
    const int root = static_cast<int>(contentsOf(model.nodes.front(), firstTriangle, firstPair));
    const glm::vec3 origin = model.nodes.front().low;
    const glm::vec3 scale = 65535.0f / (model.nodes.front().high - origin);
    const auto packBox = [&](const RayNode& node, std::uint16_t* low, std::uint16_t* high)
    {
        for (int axis = 0; axis < 3; ++axis)
        {
            const float from = std::floor((node.low[axis] - origin[axis]) * scale[axis]) - 1.0f;
            const float to = std::ceil((node.high[axis] - origin[axis]) * scale[axis]) + 1.0f;
            low[axis] = static_cast<std::uint16_t>(std::clamp(from, 0.0f, 65535.0f));
            high[axis] = static_cast<std::uint16_t>(std::clamp(to, 0.0f, 65535.0f));
        }
    };

    // The first node is the whole tree. After it, the children always come in pairs.
    for (std::size_t i = 1; i + 1 < model.nodes.size(); i += 2)
    {
        NodePair pair;
        packBox(model.nodes[i], pair.lowA, pair.highA);
        packBox(model.nodes[i + 1], pair.lowB, pair.highB);
        const std::uint32_t inA = contentsOf(model.nodes[i], firstTriangle, firstPair);
        const std::uint32_t inB = contentsOf(model.nodes[i + 1], firstTriangle, firstPair);
        pair.inA[0] = static_cast<std::uint16_t>(inA & 0xFFFFu);
        pair.inA[1] = static_cast<std::uint16_t>(inA >> 16);
        pair.inB[0] = static_cast<std::uint16_t>(inB & 0xFFFFu);
        pair.inB[1] = static_cast<std::uint16_t>(inB >> 16);
        pairs.push_back(pair);
    }
    return root;
}

} // namespace engine
