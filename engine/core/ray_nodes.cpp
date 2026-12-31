#include "engine/core/mesh_data.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <utility>

namespace engine
{

namespace
{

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
    explicit NodeBuilder(MeshData& target)
        : mesh(target)
    {
        const std::size_t count = mesh.vertices.size() / 3;
        for (std::size_t i = 0; i < count; ++i)
        {
            Bounds bounds;
            for (std::size_t corner = 0; corner < 3; ++corner)
            {
                const glm::vec3& position = mesh.vertices[3 * i + corner].position;
                bounds.add({position, position});
            }
            triangleBounds.push_back(bounds);
        }
        order.resize(count);
        std::iota(order.begin(), order.end(), std::size_t{0});

        nodes.emplace_back();
        split(0, 0, count);

        // Put the triangles in the order the nodes refer to.
        std::vector<MeshVertex> sorted;
        sorted.reserve(mesh.vertices.size());
        for (const std::size_t triangle : order)
        {
            const auto first = mesh.vertices.begin() + static_cast<std::ptrdiff_t>(3 * triangle);
            sorted.insert(sorted.end(), first, first + 3);
        }
        mesh.vertices = std::move(sorted);
    }

    std::vector<RayNode> take()
    {
        return std::move(nodes);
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
        nodes[node].low = whole.low;
        nodes[node].high = whole.high;

        const std::size_t count = end - begin;
        if (count <= 3)
        {
            nodes[node].first = static_cast<float>(begin);
            nodes[node].count = static_cast<float>(count);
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
        if (bestCost > 0.999f * whole.area() * static_cast<float>(count))
        {
            // Nothing to gain, as with triangles on top of each other: keep both halves equal.
            bestSplit = begin + count / 2;
        }
        sortAlong(bestAxis, begin, end);

        const std::size_t children = nodes.size();
        nodes.resize(children + 2);
        nodes[node].first = static_cast<float>(children);
        nodes[node].count = 0.0f;
        split(children, begin, bestSplit);
        split(children + 1, bestSplit, end);
    }

    MeshData& mesh;
    std::vector<RayNode> nodes;
    std::vector<Bounds> triangleBounds;
    std::vector<std::size_t> order;
};

} // namespace

std::vector<RayNode> sortForRays(MeshData& mesh)
{
    if (!mesh.triangles.empty())
    {
        // Give every triangle its own three vertices.
        MeshData apart;
        for (const std::uint32_t corner : mesh.triangles)
        {
            apart.vertices.push_back(mesh.vertices[corner]);
        }
        mesh = std::move(apart);
    }
    return NodeBuilder(mesh).take();
}

} // namespace engine
