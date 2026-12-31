#include "engine/objects/tree_model.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>

namespace engine
{

namespace
{

const int deepest = 5;  // branching levels above the trunk

class Grower
{
public:
    Grower(unsigned seed, TreeStyle style)
        : random(seed),
          gloomy(style == TreeStyle::Gloomy)
    {
    }

    TreeModel grow()
    {
        const float most = gloomy ? 0.30f : 0.12f;
        const glm::vec3 lean(between(-most, most), 1.0f, between(-most, most));
        branch(glm::vec3(0.0f, -0.05f, 0.0f), glm::normalize(lean), 1.25f, 0.17f, 0);
        placeLeaves();
        return std::move(model);
    }

private:
    struct LeafSpot
    {
        glm::vec3 position;
        glm::vec3 direction;
    };

    float between(float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    }

    glm::vec3 anyDirection()
    {
        const float y = between(-1.0f, 1.0f);
        const float angle = between(0.0f, glm::two_pi<float>());
        const float r = std::sqrt(1.0f - y * y);
        return {r * std::cos(angle), y, r * std::sin(angle)};
    }

    static glm::vec3 sideways(const glm::vec3& direction)
    {
        const glm::vec3 other = std::abs(direction.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f)
                                                             : glm::vec3(1.0f, 0.0f, 0.0f);
        return glm::normalize(glm::cross(direction, other));
    }

    // A direction "angle" away from the given one, turned "around" it.
    static glm::vec3 fork(const glm::vec3& direction, float angle, float around)
    {
        const glm::vec3 a = sideways(direction);
        const glm::vec3 b = glm::cross(direction, a);
        return glm::normalize(direction * std::cos(angle) +
                              (a * std::cos(around) + b * std::sin(around)) * std::sin(angle));
    }

    void branch(glm::vec3 position, glm::vec3 direction, float length, float radius, int depth)
    {
        const int pieces = depth == 0 ? 7 : (depth <= 2 ? 5 : 3);
        const int sides = std::max(4, 12 - 2 * depth);
        const float endRadius = radius * (depth == deepest ? 0.35f : 0.62f);
        const float start = between(0.0f, glm::two_pi<float>());

        glm::vec3 side = sideways(direction);
        std::vector<TreeVertex> ring = makeRing(position, direction, side, trunkFlare(radius, depth, 0.0f),
                                                sides, 0.0f, start);
        float along = 0.0f;
        for (int i = 1; i <= pieces; ++i)
        {
            // Wander a little and bend up towards the light.
            const float wander = (depth == 0 ? 0.10f : 0.20f) * (gloomy ? 2.1f : 1.0f);
            const float rise = gloomy ? 0.10f - 0.085f * static_cast<float>(depth)  // the ends hang down
                                      : (depth == 0 ? 0.05f : 0.10f);
            const glm::vec3 up(0.0f, rise, 0.0f);
            direction = glm::normalize(direction + wander * anyDirection() + up);
            position += direction * (length / static_cast<float>(pieces));
            along += length / static_cast<float>(pieces);
            side = glm::normalize(side - direction * glm::dot(side, direction));

            const float part = static_cast<float>(i) / static_cast<float>(pieces);
            const float thickness = trunkFlare(glm::mix(radius, endRadius, part), depth, part);
            std::vector<TreeVertex> next =
                makeRing(position, direction, side, thickness, sides, along, start);
            joinRings(ring, next);
            ring = std::move(next);

            // Twigs along the way keep the inside of the crown from being bare.
            if (depth >= 1 && depth < deepest && i < pieces && between(0.0f, 1.0f) < 0.45f)
            {
                const glm::vec3 aside = fork(direction, between(0.6f, 1.1f),
                                             between(0.0f, glm::two_pi<float>()));
                branch(position, aside, length * 0.5f, thickness * 0.45f, std::max(depth + 1, deepest - 1));
            }
            if (depth >= deepest - 1)
            {
                leafSpots.push_back({position, direction});
            }
        }

        if (depth == deepest)
        {
            return;
        }
        const int forks = depth == 0 ? 4 : (between(0.0f, 1.0f) < 0.45f ? 3 : 2);
        const float turn = between(0.0f, glm::two_pi<float>());
        for (int i = 0; i < forks; ++i)
        {
            const float around = turn + glm::two_pi<float>() * static_cast<float>(i) /
                                            static_cast<float>(forks) + between(-0.4f, 0.4f);
            const float angle = depth == 0 ? between(0.55f, 0.95f) : between(0.35f, 0.75f);
            branch(position, fork(direction, angle, around), length * between(0.66f, 0.84f),
                   endRadius * between(0.72f, 0.92f), depth + 1);
        }
    }

    // The trunk widens where it meets the ground.
    static float trunkFlare(float radius, int depth, float part)
    {
        return depth == 0 ? radius * (1.0f + 0.7f * std::exp(-9.0f * part)) : radius;
    }

    static std::vector<TreeVertex> makeRing(const glm::vec3& center, const glm::vec3& direction,
                                            const glm::vec3& side, float radius, int sides,
                                            float along, float start)
    {
        const glm::vec3 other = glm::cross(direction, side);
        std::vector<TreeVertex> ring;
        for (int i = 0; i <= sides; ++i)
        {
            const float around = static_cast<float>(i) / static_cast<float>(sides);
            const float angle = start + around * glm::two_pi<float>();
            const glm::vec3 out = side * std::cos(angle) + other * std::sin(angle);
            ring.push_back({center + out * radius, along, out, 10.0f + around});
        }
        return ring;
    }

    void joinRings(const std::vector<TreeVertex>& low, const std::vector<TreeVertex>& high)
    {
        for (std::size_t i = 0; i + 1 < low.size(); ++i)
        {
            model.vertices.insert(model.vertices.end(),
                                  {low[i], low[i + 1], high[i + 1], low[i], high[i + 1], high[i]});
        }
    }

    void placeLeaves()
    {
        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(-std::numeric_limits<float>::max());
        for (const LeafSpot& spot : leafSpots)
        {
            low = glm::min(low, spot.position);
            high = glm::max(high, spot.position);
        }
        model.crownCenter = 0.5f * (low + high);
        model.crownRadius = 0.5f * glm::length(high - low) / std::sqrt(3.0f) + 0.2f;

        const int leafCount = gloomy ? 650 : 6500;
        for (int i = 0; i < leafCount; ++i)
        {
            const LeafSpot& spot =
                leafSpots[std::uniform_int_distribution<std::size_t>(0, leafSpots.size() - 1)(random)];
            addLeaf(spot.position + 0.09f * between(0.0f, 1.0f) * anyDirection(),
                    glm::normalize(spot.direction + (gloomy ? 0.6f : 1.1f) * anyDirection() +
                                   glm::vec3(0.0f, gloomy ? -1.5f : -0.25f, 0.0f)));
        }
    }

    void addLeaf(const glm::vec3& stem, const glm::vec3& direction)
    {
        const float length = between(0.11f, 0.19f) * (gloomy ? 1.25f : 1.0f);
        const float width = length * between(0.22f, 0.30f);
        const float shade = 4.0f * static_cast<float>(std::uniform_int_distribution<int>(0, 15)(random));

        // Leaves mostly face the sky, and each half is folded up along the middle.
        glm::vec3 across = glm::cross(direction, glm::normalize(glm::vec3(0.0f, 1.0f, 0.0f) +
                                                                0.7f * anyDirection()));
        across = glm::normalize(across + 1e-4f);
        const glm::vec3 face = glm::normalize(glm::cross(across, direction));

        // Leaning the normals outwards makes the crown light up like one round shape.
        const glm::vec3 outwards = glm::normalize(stem - model.crownCenter + 1e-4f);

        for (const float half : {-1.0f, 1.0f})
        {
            const glm::vec3 open = glm::normalize(across * half + 0.35f * face);
            glm::vec3 normal = glm::normalize(face - 0.35f * half * across);
            normal = glm::normalize(0.55f * normal + 0.75f * outwards);
            const auto corner = [&](float u, float v)
            {
                const float droop = -0.10f * u * u * length;
                const glm::vec3 position = stem + direction * (u * length) + open * (v * width) +
                                           glm::vec3(0.0f, droop, 0.0f);
                return TreeVertex{position, half * v + shade, normal, u};
            };
            const TreeVertex base = corner(0.0f, 0.0f);
            const TreeVertex wide = corner(0.32f, 1.0f);
            const TreeVertex narrow = corner(0.72f, 0.72f);
            const TreeVertex tip = corner(1.0f, 0.0f);
            model.vertices.insert(model.vertices.end(), {base, wide, narrow, base, narrow, tip});
        }
    }

    std::mt19937 random;
    bool gloomy;
    TreeModel model;
    std::vector<LeafSpot> leafSpots;
};

struct Bounds
{
    glm::vec3 low{std::numeric_limits<float>::max()};
    glm::vec3 high{-std::numeric_limits<float>::max()};

    void add(const Bounds& other)
    {
        low = glm::min(low, other.low);
        high = glm::max(high, other.high);
    }

    float area() const
    {
        const glm::vec3 size = high - low;
        return size.x * size.y + size.y * size.z + size.z * size.x;
    }
};

// Sorts the triangles into boxes within boxes. Each box is split where a ray is
// expected to have the least work left (the surface area heuristic).
class NodeBuilder
{
public:
    explicit NodeBuilder(TreeModel& target)
        : model(target)
    {
        const std::size_t count = model.vertices.size() / 3;
        for (std::size_t i = 0; i < count; ++i)
        {
            Bounds bounds;
            for (std::size_t corner = 0; corner < 3; ++corner)
            {
                const glm::vec3& position = model.vertices[3 * i + corner].position;
                bounds.add({position, position});
            }
            triangleBounds.push_back(bounds);
        }
        order.resize(count);
        std::iota(order.begin(), order.end(), std::size_t{0});

        model.nodes.emplace_back();
        split(0, 0, count);

        // Put the triangles in the order the nodes refer to.
        std::vector<TreeVertex> sorted;
        sorted.reserve(model.vertices.size());
        for (const std::size_t triangle : order)
        {
            const auto first = model.vertices.begin() + static_cast<std::ptrdiff_t>(3 * triangle);
            sorted.insert(sorted.end(), first, first + 3);
        }
        model.vertices = std::move(sorted);
    }

private:
    void sortAlong(int axis, std::size_t begin, std::size_t end)
    {
        std::sort(order.begin() + static_cast<std::ptrdiff_t>(begin),
                  order.begin() + static_cast<std::ptrdiff_t>(end),
                  [this, axis](std::size_t a, std::size_t b)
                  {
                      const Bounds& first = triangleBounds[a];
                      const Bounds& second = triangleBounds[b];
                      return first.low[axis] + first.high[axis] < second.low[axis] + second.high[axis];
                  });
    }

    void split(std::size_t node, std::size_t begin, std::size_t end)
    {
        Bounds whole;
        for (std::size_t i = begin; i < end; ++i)
        {
            whole.add(triangleBounds[order[i]]);
        }
        model.nodes[node].low = whole.low;
        model.nodes[node].high = whole.high;

        const std::size_t count = end - begin;
        if (count <= 3)
        {
            model.nodes[node].first = static_cast<float>(begin);
            model.nodes[node].count = static_cast<float>(count);
            return;
        }

        float bestCost = std::numeric_limits<float>::max();
        int bestAxis = 0;
        std::size_t bestSplit = begin + count / 2;
        std::vector<float> areaAfter(count);
        for (int axis = 0; axis < 3; ++axis)
        {
            sortAlong(axis, begin, end);
            Bounds right;
            for (std::size_t i = count; i-- > 1;)
            {
                right.add(triangleBounds[order[begin + i]]);
                areaAfter[i] = right.area();
            }
            Bounds left;
            for (std::size_t i = 1; i < count; ++i)
            {
                left.add(triangleBounds[order[begin + i - 1]]);
                const float cost = left.area() * static_cast<float>(i) +
                                   areaAfter[i] * static_cast<float>(count - i);
                if (cost < bestCost)
                {
                    bestCost = cost;
                    bestAxis = axis;
                    bestSplit = begin + i;
                }
            }
        }
        sortAlong(bestAxis, begin, end);

        const std::size_t children = model.nodes.size();
        model.nodes.resize(children + 2);
        model.nodes[node].first = static_cast<float>(children);
        model.nodes[node].count = 0.0f;
        split(children, begin, bestSplit);
        split(children + 1, bestSplit, end);
    }

    TreeModel& model;
    std::vector<Bounds> triangleBounds;
    std::vector<std::size_t> order;
};

} // namespace

TreeModel growTree(unsigned seed, TreeStyle style)
{
    TreeModel model = Grower(seed, style).grow();
    NodeBuilder builder(model);
    return model;
}

} // namespace engine
