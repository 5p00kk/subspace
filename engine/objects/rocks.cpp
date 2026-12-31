#include "engine/objects/rocks.hpp"

#include "engine/objects/ground.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace engine
{

namespace
{

// A ball that is cut flat on many sides, as if it had broken along cracks.
class RockShape
{
public:
    RockShape(std::mt19937& random, float size)
    {
        const auto between = [&random](float low, float high)
        {
            return std::uniform_real_distribution<float>(low, high)(random);
        };
        stretch = size * glm::vec3(between(0.8f, 1.35f), between(0.85f, 1.35f), between(0.8f, 1.35f));
        for (int i = 0; i < 13; ++i)
        {
            const float y = between(-0.6f, 1.0f);
            const float angle = between(0.0f, glm::two_pi<float>());
            const float r = std::sqrt(1.0f - y * y);
            cuts.push_back({r * std::cos(angle), y, r * std::sin(angle), between(0.62f, 0.95f)});
        }
        shift = between(0.0f, 50.0f);
    }

    glm::vec3 at(float across, float up) const
    {
        const glm::vec3 direction(std::cos(up) * std::cos(across), std::sin(up), std::cos(up) * std::sin(across));
        float radius = 1.0f;
        for (const glm::vec4& cut : cuts)
        {
            const float facing = glm::dot(direction, glm::vec3(cut));
            if (facing > 0.05f)
            {
                // Blended a little, so that the edges are worn.
                const float other = cut.w / facing;
                const float blend = std::max(0.10f - std::abs(radius - other), 0.0f) / 0.10f;
                radius = std::min(radius, other) - 0.025f * blend * blend;
            }
        }
        radius += 0.018f * std::sin(9.0f * direction.x + shift) * std::sin(11.0f * direction.y + 2.0f * shift) +
                  0.012f * std::sin(17.0f * direction.z - shift) * std::sin(15.0f * direction.x);
        return radius * direction * stretch;
    }

private:
    glm::vec3 stretch;
    std::vector<glm::vec4> cuts;  // direction and distance
    float shift = 0.0f;
};

MeshData makeMesh(const RockShape& shape)
{
    const int around = 44;
    const int rows = 26;
    const float lowest = -0.9f;  // radians; the rest is deep in the ground
    MeshData mesh;
    for (int row = 0; row <= rows; ++row)
    {
        for (int i = 0; i <= around; ++i)
        {
            const float up = glm::mix(lowest, glm::half_pi<float>() - 0.001f, static_cast<float>(row) / static_cast<float>(rows));
            const float across = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(around);
            const float e = 0.02f;
            const float higher = std::min(up + e, glm::half_pi<float>() - 0.0005f);
            const glm::vec3 normal = glm::cross(shape.at(across, higher) - shape.at(across, up - e),
                                                shape.at(across + e, up) - shape.at(across - e, up));
            const bool top = row == rows;
            mesh.vertices.push_back({shape.at(across, up), 0.0f,
                                     top ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::normalize(normal), 0.0f});
        }
    }
    for (int row = 0; row < rows; ++row)
    {
        for (int i = 0; i < around; ++i)
        {
            const std::uint32_t a = static_cast<std::uint32_t>(row * (around + 1) + i);
            const std::uint32_t b = a + static_cast<std::uint32_t>(around) + 1;
            mesh.triangles.insert(mesh.triangles.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return mesh;
}

} // namespace

std::vector<Rock> makeRocks()
{
    std::mt19937 random(4);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    std::vector<Rock> rocks;
    const int groups = 13;
    for (int group = 0; group < groups; ++group)
    {
        // The golden angle spreads them evenly without a pattern.
        const float angle = 2.39996f * static_cast<float>(group) + between(-0.3f, 0.3f);
        const float distance = 3.4f + 1.15f * static_cast<float>(group) + between(-0.4f, 0.4f);
        const glm::vec2 middle = distance * glm::vec2(std::cos(angle), std::sin(angle));
        const float size = between(0.35f, 0.75f) + 0.035f * static_cast<float>(group);

        // A big one, with smaller ones that broke off.
        const int count = std::uniform_int_distribution<int>(1, 4)(random);
        for (int i = 0; i < count; ++i)
        {
            const float turn = between(0.0f, glm::two_pi<float>());
            const float part = i == 0 ? 1.0f : between(0.18f, 0.45f);
            const glm::vec2 place = middle + (i == 0 ? 0.0f : size * between(1.1f, 1.8f)) *
                                                 glm::vec2(std::cos(turn), std::sin(turn));
            rocks.push_back({{place.x, groundHeight(place.x, place.y) + 0.15f * size * part, place.y},
                             makeMesh(RockShape(random, size * part))});
        }
    }
    return rocks;
}

} // namespace engine
