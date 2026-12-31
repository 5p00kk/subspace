#pragma once

#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

namespace engine
{

// One leaf, folded up along the middle. See tree_model.hpp for its u and v.
struct Leaf
{
    glm::vec3 stem;
    glm::vec3 direction;  // from the stem to the tip
    glm::vec3 across;     // at a right angle to it
    float length;
    float width;
    int shade;            // from 0 to 15
};

// Adds its triangles to a mesh. Leaves light up like one round shape around "crownCenter".
void addLeaf(MeshData& mesh, const Leaf& leaf, const glm::vec3& crownCenter);

} // namespace engine
