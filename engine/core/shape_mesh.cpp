#include "engine/core/mesh_data.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace engine
{

namespace
{

// Surface nets: every small cube that the surface passes through gets one vertex, and
// neighbouring cubes are joined up. Gives smooth, even triangles.
class ShapeMesher
{
public:
    ShapeMesher(const Shape& distance, const glm::vec3& boxLow, const glm::vec3& boxHigh, float detail)
        : shape(distance),
          low(boxLow),
          step(detail),
          size(glm::ivec3(glm::ceil((boxHigh - boxLow) / detail)) + 1)
    {
        measure();
        placeVertices();
        joinVertices();
    }

    MeshData mesh;

private:
    std::size_t indexOf(const glm::ivec3& cell) const
    {
        return static_cast<std::size_t>(cell.x) +
               static_cast<std::size_t>(size.x) *
                   (static_cast<std::size_t>(cell.y) + static_cast<std::size_t>(size.y) * static_cast<std::size_t>(cell.z));
    }

    glm::vec3 placeOf(const glm::ivec3& cell) const
    {
        return low + step * glm::vec3(cell);
    }

    template <typename Work>
    static void forEach(const glm::ivec3& first, const glm::ivec3& end, const Work& work)
    {
        for (int z = first.z; z < end.z; ++z)
        {
            for (int y = first.y; y < end.y; ++y)
            {
                for (int x = first.x; x < end.x; ++x)
                {
                    work(glm::ivec3(x, y, z));
                }
            }
        }
    }

    // The distance at every grid point. Far from the surface one look per block will do.
    void measure()
    {
        const int block = 8;
        const float reach = step * static_cast<float>(block) * 0.5f * std::sqrt(3.0f);
        distances.resize(static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y) *
                         static_cast<std::size_t>(size.z));
        forEach(glm::ivec3(0), (size + block - 1) / block, [&](const glm::ivec3& part)
        {
            const glm::ivec3 first = part * block;
            const float middle = shape(placeOf(first) + 0.5f * step * static_cast<float>(block));
            forEach(first, glm::min(first + block, size), [&](const glm::ivec3& cell)
            {
                distances[indexOf(cell)] = std::abs(middle) > reach ? middle : shape(placeOf(cell));
            });
        });
    }

    glm::vec3 slopeAt(const glm::vec3& place) const
    {
        const float e = 0.25f * step;
        const glm::vec3 slope(shape(place + glm::vec3(e, 0.0f, 0.0f)) - shape(place - glm::vec3(e, 0.0f, 0.0f)),
                              shape(place + glm::vec3(0.0f, e, 0.0f)) - shape(place - glm::vec3(0.0f, e, 0.0f)),
                              shape(place + glm::vec3(0.0f, 0.0f, e)) - shape(place - glm::vec3(0.0f, 0.0f, e)));
        return slope / std::max(glm::length(slope), 1e-12f);
    }

    void placeVertices()
    {
        vertexOf.assign(distances.size(), 0);
        forEach(glm::ivec3(0), size - 1, [&](const glm::ivec3& cell)
        {
            // Where the surface crosses the cube's edges, on average.
            glm::vec3 sum(0.0f);
            int crossings = 0;
            for (int corner = 0; corner < 8; ++corner)
            {
                const glm::ivec3 from(corner & 1, (corner >> 1) & 1, corner >> 2);
                for (int axis = 0; axis < 3; ++axis)
                {
                    if (from[axis] == 1)
                    {
                        continue;
                    }
                    glm::ivec3 to = from;
                    to[axis] = 1;
                    const float a = distances[indexOf(cell + from)];
                    const float b = distances[indexOf(cell + to)];
                    if ((a < 0.0f) != (b < 0.0f))
                    {
                        sum += glm::mix(glm::vec3(from), glm::vec3(to), a / (a - b));
                        ++crossings;
                    }
                }
            }
            if (crossings == 0)
            {
                return;
            }

            // Then move onto the surface itself.
            glm::vec3 place = placeOf(cell) + step * sum / static_cast<float>(crossings);
            place -= glm::clamp(shape(place), -0.5f * step, 0.5f * step) * slopeAt(place);
            vertexOf[indexOf(cell)] = static_cast<std::uint32_t>(mesh.vertices.size());
            mesh.vertices.push_back({place, 0.0f, slopeAt(place), 0.0f});
        });
    }

    // Around every grid edge that goes through the surface lie four cubes with a vertex.
    void joinVertices()
    {
        forEach(glm::ivec3(1), size - 1, [&](const glm::ivec3& cell)
        {
            for (int axis = 0; axis < 3; ++axis)
            {
                glm::ivec3 next = cell;
                ++next[axis];
                const bool inside = distances[indexOf(cell)] < 0.0f;
                if (inside == (distances[indexOf(next)] < 0.0f))
                {
                    continue;
                }
                glm::ivec3 right(0);
                glm::ivec3 up(0);
                right[(axis + 1) % 3] = 1;
                up[(axis + 2) % 3] = 1;
                const std::uint32_t a = vertexOf[indexOf(cell - right - up)];
                std::uint32_t b = vertexOf[indexOf(cell - up)];
                const std::uint32_t c = vertexOf[indexOf(cell)];
                std::uint32_t d = vertexOf[indexOf(cell - right)];
                if (!inside)
                {
                    std::swap(b, d);  // counter-clockwise seen from outside
                }
                mesh.triangles.insert(mesh.triangles.end(), {a, b, c, a, c, d});
            }
        });
    }

    const Shape& shape;
    glm::vec3 low;
    float step;
    glm::ivec3 size;  // grid points along each axis
    std::vector<float> distances;
    std::vector<std::uint32_t> vertexOf;  // of the cube that starts at a grid point
};

} // namespace

MeshData meshFromShape(const Shape& shape, const glm::vec3& low, const glm::vec3& high, float detail)
{
    return std::move(ShapeMesher(shape, low, high, detail).mesh);
}

} // namespace engine
