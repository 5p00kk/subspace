#pragma once

#include "engine/objects/tree_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine
{

// The two children of a node, made small, because reading them is most of the work of
// following a ray. Shaders read this as four entries of four numbers.
struct NodePair
{
    std::uint16_t lowA[3];
    std::uint16_t highA[3];
    std::uint16_t lowB[3];
    std::uint16_t highB[3];
    std::uint16_t inA[2];  // what is in it: the lower and upper half of one number
    std::uint16_t inB[2];
};
static_assert(sizeof(NodePair) == 32);

// Adds the nodes of a tree to a list that several trees share, and returns what is in the
// tree's first node, which itself is not in the list. "firstTriangle" is where the tree's
// triangles start in a list of their own.
int packNodes(const TreeModel& model, std::size_t firstTriangle, std::vector<NodePair>& pairs);

} // namespace engine
