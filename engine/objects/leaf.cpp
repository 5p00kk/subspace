#include "engine/objects/leaf.hpp"

namespace engine
{

void addLeaf(MeshData& mesh, const Leaf& leaf, const glm::vec3& crownCenter)
{
    const glm::vec3 face = glm::normalize(glm::cross(leaf.across, leaf.direction));
    const float shade = 4.0f * static_cast<float>(leaf.shade);

    // Leaning the normals outwards makes the crown light up like one round shape.
    const glm::vec3 outwards = glm::normalize(leaf.stem - crownCenter + 1e-4f);

    for (const float half : {-1.0f, 1.0f})
    {
        const glm::vec3 open = glm::normalize(leaf.across * half + 0.35f * face);
        glm::vec3 normal = glm::normalize(face - 0.35f * half * leaf.across);
        normal = glm::normalize(0.55f * normal + 0.75f * outwards);
        const auto corner = [&](float u, float v)
        {
            const float droop = -0.10f * u * u * leaf.length;
            const glm::vec3 position = leaf.stem + leaf.direction * (u * leaf.length) +
                                       open * (v * leaf.width) + glm::vec3(0.0f, droop, 0.0f);
            return MeshVertex{position, half * v + shade, normal, u};
        };
        const MeshVertex base = corner(0.0f, 0.0f);
        const MeshVertex wide = corner(0.32f, 1.0f);
        const MeshVertex narrow = corner(0.72f, 0.72f);
        const MeshVertex tip = corner(1.0f, 0.0f);
        mesh.vertices.insert(mesh.vertices.end(), {base, wide, narrow, base, narrow, tip});
    }
}

} // namespace engine
