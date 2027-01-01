#include "engine/objects/mountain.hpp"

#include "engine/core/geometry.hpp"
#include "engine/objects/ground.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <future>
#include <random>
#include <utility>

namespace engine
{

namespace
{

using HeightAt = std::function<float(float x, float z)>;

// 1 on sharp ridges and lower in between, in several sizes.
float ridges(float x, float z, unsigned seed, int sizes)
{
    float sum = 0.0f;
    float share = 0.55f;
    float above = 1.0f;
    for (int i = 0; i < sizes; ++i)
    {
        const float ridge = 1.0f - 1.9f * std::abs(perlin(x, z, seed + static_cast<unsigned>(i)));
        above = ridge * ridge * std::clamp(0.3f + above, 0.0f, 1.0f);  // small ridges only on the big ones
        sum += share * above;
        share *= 0.5f;
        const float turned = 1.64f * x + 1.20f * z + 3.1f;
        z = 1.64f * z - 1.20f * x + 7.7f;
        x = turned;
    }
    return sum;
}

// A land of rings around the middle. "open" is left at 1.
MeshData makeRings(const std::vector<float>& radii, std::uint32_t around, const HeightAt& heightAt)
{
    MeshData mesh;
    mesh.vertices.reserve(radii.size() * around);
    for (std::size_t ring = 0; ring < radii.size(); ++ring)
    {
        const float step = 0.6f * std::max(radii[std::min(ring + 1, radii.size() - 1)] - radii[ring], 0.05f);
        for (std::uint32_t i = 0; i < around; ++i)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(around);
            const float x = radii[ring] * std::cos(angle);
            const float z = radii[ring] * std::sin(angle);
            const glm::vec3 normal(heightAt(x - step, z) - heightAt(x + step, z), 2.0f * step, heightAt(x, z - step) - heightAt(x, z + step));
            mesh.vertices.push_back({{x, heightAt(x, z), z}, 1.0f, glm::normalize(normal), 0.0f});
        }
    }
    for (std::uint32_t ring = 0; ring + 1 < radii.size(); ++ring)
    {
        for (std::uint32_t i = 0; i < around; ++i)
        {
            const std::uint32_t a = ring * around + i;
            const std::uint32_t b = ring * around + (i + 1) % around;
            mesh.triangles.insert(mesh.triangles.end(), {a, b, a + around, b, b + around, a + around});
        }
    }
    return mesh;
}

// Puts together what stands on the mountain.
class Builder
{
public:
    MeshData mesh;

    // Where each of the things stands, and its first corner.
    std::vector<std::pair<std::size_t, glm::vec3>> starts;

    // What comes next stands here.
    void moveTo(const glm::vec3& newPlace, float newYaw, float newSize)
    {
        place = newPlace;
        starts.emplace_back(mesh.vertices.size(), newPlace);
        cosine = std::cos(newYaw);
        sine = std::sin(newYaw);
        size = newSize;
    }

    glm::vec3 put(const glm::vec3& p) const
    {
        return place + size * turned(p);
    }

    // Something round, from a line of (radius, height). Between two points it is straight; a point
    // that comes twice makes a sharp edge.
    void addRound(const std::vector<glm::vec2>& line, std::uint32_t around)
    {
        const std::uint32_t first = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::size_t i = 0; i < line.size(); ++i)
        {
            const glm::vec2 before = i > 0 ? line[i] - line[i - 1] : glm::vec2(0.0f);
            const glm::vec2 after = i + 1 < line.size() ? line[i + 1] - line[i] : glm::vec2(0.0f);
            const auto unit = [](const glm::vec2& way)
            {
                return glm::length(way) > 1e-5f ? glm::normalize(way) : glm::vec2(0.0f);
            };
            const glm::vec2 way = unit(unit(before) + unit(after));
            for (std::uint32_t k = 0; k < around; ++k)
            {
                const float angle = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(around);
                const glm::vec3 side(std::cos(angle), 0.0f, std::sin(angle));
                const glm::vec3 normal = glm::normalize(way.y * side - glm::vec3(0.0f, way.x, 0.0f) + 1e-6f * side);
                addVertex(line[i].x * side + glm::vec3(0.0f, line[i].y, 0.0f), normal, 0.75f + 0.25f * normal.y);
            }
        }
        joinRows(first, static_cast<std::uint32_t>(line.size()), around);
    }

    // A stone: a ball cut by planes, and a little rough. "half" are about half its sizes.
    void addStone(std::mt19937& random, const glm::vec3& middle, const glm::vec3& half, float smooth, std::uint32_t around)
    {
        std::uniform_real_distribution<float> part(-1.0f, 1.0f);
        std::vector<glm::vec4> cuts;
        for (int i = 0; i < 15; ++i)
        {
            const glm::vec3 way(part(random), part(random), part(random));
            if (glm::length(way) > 0.1f)
            {
                cuts.emplace_back(glm::normalize(way), glm::mix(0.68f, 0.98f, 0.5f + 0.5f * part(random)));
            }
        }
        const float shift = 20.0f * part(random);
        const auto surface = [&](const glm::vec3& way)
        {
            float radius = 1.0f;
            for (const glm::vec4& cut : cuts)
            {
                const float toward = glm::dot(way, glm::vec3(cut));
                if (toward > 0.05f)
                {
                    radius = std::min(radius, cut.w / toward);
                }
            }
            radius = glm::mix(radius, 0.9f, smooth);
            const float rough = perlin(2.3f * way.x + shift, 2.3f * way.z + 2.0f * way.y, 91) + 0.5f * perlin(5.5f * way.x + shift, 5.5f * way.y - 3.0f * way.z, 92);
            return way * (radius + 0.10f * (1.0f - 0.7f * smooth) * rough) * half;
        };
        const std::uint32_t rows = around / 2 + 1;
        const std::uint32_t first = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::uint32_t row = 0; row < rows; ++row)
        {
            const float up = glm::pi<float>() * (static_cast<float>(row) / static_cast<float>(rows - 1) - 0.5f) * 0.998f;
            for (std::uint32_t k = 0; k < around; ++k)
            {
                const auto at = [&](float u, float v)
                {
                    return surface({std::cos(u) * std::cos(v), std::sin(u), std::cos(u) * std::sin(v)});
                };
                const float across = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(around);
                const float e = 0.04f;
                const glm::vec3 there = at(up, across);
                glm::vec3 normal = glm::cross(at(up, across + e) - at(up, across - e), at(std::min(up + e, 1.56f), across) - at(std::max(up - e, -1.56f), across));
                normal = glm::dot(normal, there) < 0.0f ? -normal : normal;
                normal = glm::length(normal) > 1e-8f ? glm::normalize(normal) : glm::normalize(there);
                addVertex(middle + there, normal, 0.62f + 0.38f * std::sin(up));
            }
        }
        joinRows(first, rows, around);
    }

private:
    glm::vec3 turned(const glm::vec3& p) const
    {
        return {cosine * p.x + sine * p.z, p.y, cosine * p.z - sine * p.x};
    }

    void addVertex(const glm::vec3& p, const glm::vec3& normal, float open)
    {
        mesh.vertices.push_back({put(p), open, turned(normal), 0.0f});
    }

    void joinRows(std::uint32_t first, std::uint32_t rows, std::uint32_t around)
    {
        for (std::uint32_t row = 0; row + 1 < rows; ++row)
        {
            for (std::uint32_t k = 0; k < around; ++k)
            {
                const std::uint32_t a = first + row * around + k;
                const std::uint32_t b = first + row * around + (k + 1) % around;
                mesh.triangles.insert(mesh.triangles.end(), {a, a + around, b, b, a + around, b + around});
            }
        }
    }

    glm::vec3 place{0.0f};
    float cosine = 1.0f;
    float sine = 0.0f;
    float size = 1.0f;
};

const glm::vec2 cairns[] = {{-7.9f, 5.3f}, {4.1f, -11.6f}, {9.3f, 6.9f}, {-2.6f, 11.7f}};

struct Boulder
{
    glm::vec2 middle;
    glm::vec3 half;
};
const Boulder boulders[] = {
    {{14.6f, -3.4f}, {1.5f, 1.3f, 1.2f}}, {{16.2f, -1.6f}, {0.9f, 0.7f, 1.0f}}, {{-15.0f, 2.6f}, {1.4f, 1.6f, 1.7f}},
    {{-14.2f, 4.9f}, {0.7f, 0.6f, 0.8f}}, {{11.4f, 11.8f}, {1.6f, 1.2f, 1.3f}}, {{-7.4f, 14.3f}, {1.3f, 1.0f, 1.0f}},
    {{13.2f, -11.4f}, {1.3f, 1.5f, 1.2f}}, {{-13.6f, -9.6f}, {1.1f, 0.9f, 1.4f}}, {{2.2f, 15.6f}, {0.8f, 0.6f, 0.7f}},
    {{1.6f, -16.2f}, {1.0f, 0.7f, 0.8f}},
};

MeshData makeLand()
{
    // Triangles smaller than a pixel would be very slow, so there are few where the ground is level. Some
    // are still needed there, because hyperbolic space bends it.
    const float level = 9.2f;
    std::vector<float> inner;
    for (float r = 0.02f; r < level; r += 0.3f)
    {
        inner.push_back(r);
    }
    inner.push_back(level);
    MeshData land = makeRings(inner, 128, mountainGround);

    std::vector<float> outer;
    float step = 0.24f;
    for (float r = level - 0.05f; r < 95.0f; r += step)
    {
        outer.push_back(r);
        step = r < 24.0f ? 0.24f : 1.05f * step;
    }
    const MeshData slopes = makeRings(outer, 400, mountainGround);
    const std::uint32_t first = static_cast<std::uint32_t>(land.vertices.size());
    land.vertices.insert(land.vertices.end(), slopes.vertices.begin(), slopes.vertices.end());
    for (const std::uint32_t corner : slopes.triangles)
    {
        land.triangles.push_back(first + corner);
    }

    // Close to a wall half of the sky is hidden.
    for (MeshVertex& vertex : land.vertices)
    {
        const glm::vec2 place(vertex.position.x, vertex.position.z);
        for (const Boulder& boulder : boulders)
        {
            const float gap = std::max(glm::distance(place, boulder.middle) - 0.8f * boulder.half.x, 0.0f);
            vertex.v *= 1.0f - 0.45f * std::exp(-2.4f * gap);
        }
    }
    return land;
}

void addThings(MountainMeshes& meshes)
{
    Builder builder;
    std::mt19937 random(8);
    std::uniform_real_distribution<float> part(-1.0f, 1.0f);
    // A low ring of stone around the foot of the tree.
    builder.moveTo(glm::vec3(0.0f), 0.0f, 1.0f);
    builder.addRound({{0.98f, 0.0f}, {0.97f, 0.085f}, {0.95f, 0.105f}, {0.80f, 0.105f}, {0.78f, 0.09f}, {0.77f, 0.0f}}, 72);

    // Flat stones, one on top of the other.
    for (const glm::vec2& cairn : cairns)
    {
        builder.moveTo({cairn.x, mountainGround(cairn.x, cairn.y) - 0.04f, cairn.y}, 3.0f * part(random), 1.0f);
        float y = 0.0f;
        float size = 0.34f + 0.05f * part(random);
        while (size > 0.06f)
        {
            const float thick = size * (0.42f + 0.10f * part(random));
            builder.addStone(random, {0.10f * size * part(random), y + 0.82f * thick, 0.10f * size * part(random)}, {size, thick, size * (0.84f + 0.12f * part(random))}, 0.72f, 30);
            y += 1.62f * thick;
            size *= 0.74f + 0.07f * part(random);
        }
    }
    for (const Boulder& boulder : boulders)
    {
        builder.moveTo({boulder.middle.x, mountainGround(boulder.middle.x, boulder.middle.y), boulder.middle.y}, 3.0f * part(random), 1.0f);
        builder.addStone(random, {0.0f, 0.25f * boulder.half.y, 0.0f}, boulder.half, 0.05f, 72);
        for (int i = 0; i < 4; ++i)
        {
            const float angle = glm::pi<float>() * part(random);
            const float size = boulder.half.x * (0.20f + 0.08f * part(random));
            const glm::vec2 side = 1.15f * boulder.half.x * glm::vec2(std::cos(angle), std::sin(angle));
            builder.addStone(random, {side.x, 0.1f * size, side.y}, size * glm::vec3(1.0f, 0.8f, 1.1f), 0.08f, 26);
        }
    }
    // In hyperbolic space they keep their shape when a matrix puts them there. The shaders want flat
    // coordinates, so find out which ones lead to the same places.
    const float radius = unitsPerRadius(Geometry::Hyperbolic);
    meshes.curvedThings = builder.mesh;
    for (std::size_t i = 0; i < builder.starts.size(); ++i)
    {
        const auto [first, middle] = builder.starts[i];
        const std::size_t end = i + 1 < builder.starts.size() ? builder.starts[i + 1].first : builder.mesh.vertices.size();
        const glm::dmat4 model = placeOnFloor(Geometry::Hyperbolic, glm::dvec3(middle));
        for (std::size_t k = first; k < end; ++k)
        {
            glm::vec3& position = meshes.curvedThings.vertices[k].position;
            glm::dvec4 point = model * glm::dvec4(glm::dvec3(position - middle) / static_cast<double>(radius), 1.0);
            point /= std::sqrt(point.w * point.w - glm::dot(glm::dvec3(point), glm::dvec3(point)));
            const double away = std::max(std::hypot(point.x, point.z), 1e-9);
            const double floor = std::asinh(away / std::sqrt(1.0 + point.y * point.y)) / away;
            position = radius * glm::vec3(glm::dvec3(point.x * floor, std::asinh(point.y), point.z * floor));
        }
    }
    meshes.things = std::move(builder.mesh);
}

// Other tops that look out of the clouds. There is a gap below the sun.
struct Peak
{
    float angle;  // degrees, to the right of straight ahead
    float away;
    float height;
    float steep;
};
const Peak farPeaks[] = {
    {-66.0f, 620.0f, 150.0f, 0.98f}, {-44.0f, 1180.0f, 150.0f, 0.86f}, {-10.0f, 1480.0f, 128.0f, 0.74f}, {12.0f, 900.0f, 168.0f, 1.02f},
    {29.0f, 1350.0f, 232.0f, 0.90f}, {58.0f, 700.0f, 150.0f, 1.04f}, {86.0f, 1180.0f, 246.0f, 0.94f}, {118.0f, 660.0f, 118.0f, 1.00f},
    {142.0f, 1050.0f, 262.0f, 0.98f}, {176.0f, 1300.0f, 250.0f, 0.90f}, {204.0f, 720.0f, 142.0f, 1.04f}, {236.0f, 1120.0f, 236.0f, 0.96f},
    {266.0f, 800.0f, 158.0f, 1.00f},
};

float peakHeight(float x, float z)
{
    // The lines along which a mountain falls are never straight.
    const float bentX = x + 46.0f * perlin(x / 150.0f, z / 150.0f, 81) + 16.0f * perlin(x / 52.0f, z / 52.0f, 83);
    const float bentZ = z + 46.0f * perlin(x / 150.0f + 9.0f, z / 150.0f, 82) + 16.0f * perlin(x / 52.0f, z / 52.0f + 5.0f, 84);
    float height = -400.0f;
    for (const Peak& peak : farPeaks)
    {
        const float angle = glm::radians(peak.angle);
        const glm::vec2 way(bentX - peak.away * std::sin(angle), bentZ + peak.away * std::cos(angle));
        const float away = glm::length(way);
        height = std::max(height, peak.height - peak.steep * away * (1.0f - 0.14f * std::min(away / 160.0f, 1.0f)) + 6.0f * std::exp(-away / 9.0f));
    }
    if (height < -190.0f)
    {
        return height;
    }
    return height + 74.0f * (ridges(x / 120.0f, z / 120.0f, 85, 6) - 0.55f);
}

MeshData makePeaks()
{
    std::vector<float> radii;
    for (float r = 330.0f; r < 1750.0f; r *= 1.0068f)
    {
        radii.push_back(r);
    }
    MeshData peaks = makeRings(radii, 1500, peakHeight);

    // Most of it is deep below the clouds, and nobody misses it.
    const float deepest = -75.0f;
    std::vector<std::uint32_t> seen;
    for (std::size_t i = 0; i < peaks.triangles.size(); i += 3)
    {
        const auto begin = peaks.triangles.begin() + static_cast<std::ptrdiff_t>(i);
        if (std::any_of(begin, begin + 3, [&](std::uint32_t corner) { return peaks.vertices[corner].position.y > deepest; }))
        {
            seen.insert(seen.end(), begin, begin + 3);
        }
    }
    peaks.triangles = std::move(seen);
    return peaks;
}

// Perlin noise that repeats after "cells".
float repeatingNoise(float x, float y, int cells, const std::vector<glm::vec2>& ways)
{
    const int cellX = static_cast<int>(std::floor(x));
    const int cellY = static_cast<int>(std::floor(y));
    const glm::vec2 inside(x - static_cast<float>(cellX), y - static_cast<float>(cellY));
    const auto corner = [&](int dx, int dy)
    {
        const std::size_t index = static_cast<std::size_t>(((cellY + dy) % cells) * 131 + ((cellX + dx) % cells) * 17 + cells) % ways.size();
        return glm::dot(ways[index], inside - glm::vec2(dx, dy));
    };
    const glm::vec2 blend = inside * inside * inside * (inside * (inside * 6.0f - 15.0f) + 10.0f);
    return glm::mix(glm::mix(corner(0, 0), corner(1, 0), blend.x), glm::mix(corner(0, 1), corner(1, 1), blend.x), blend.y);
}

// Round heads next to each other, each with a place and a size of its own, from 0 to 1. The same
// again after "cells".
float roundHeads(const glm::vec2& place, int cells, const std::vector<glm::vec3>& heads)
{
    const glm::ivec2 cell(glm::floor(place));
    float highest = 0.0f;
    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            const glm::ivec2 there = cell + glm::ivec2(dx, dy);
            const glm::ivec2 same = (there + cells) % cells;
            const glm::vec3& head = heads[static_cast<std::size_t>(same.y * 131 + same.x * 17 + cells) % heads.size()];
            const glm::vec2 way = place - glm::vec2(there) - 0.15f - 0.70f * glm::vec2(head);
            const float size = 0.62f + 0.35f * head.z;
            highest = std::max(highest, size * std::sqrt(std::max(1.0f - glm::dot(way, way) / (size * size), 0.0f)));
        }
    }
    return highest;
}

} // namespace

float mountainGround(float x, float z)
{
    const float r = std::sqrt(x * x + z * z);
    const float snow = glm::smoothstep(courtRadius - 0.7f, courtRadius + 3.5f, r);
    if (snow <= 0.0f)
    {
        return 0.0f;
    }
    const float drifts = 0.30f + 0.75f * perlin(x / 6.5f + 0.3f * z / 6.5f, z / 4.6f, 71) + 0.20f * perlin(x / 2.2f, z / 1.7f, 72);

    // The edge is not a circle, and rocks come out of the snow where it gets steep.
    const float edge = 18.6f + 3.4f * perlin(1.6f * x / r, 1.6f * z / r, 73) + 1.1f * perlin(5.0f * x / r, 5.0f * z / r, 74);
    const float beyond = std::max(r - edge, 0.0f);
    const float down = 1.35f * (std::sqrt(beyond * beyond + 7.0f) - std::sqrt(7.0f));
    const float rough = glm::smoothstep(0.5f, 9.0f, beyond);
    return snow * drifts * (1.0f - 0.5f * rough) - down + rough * 5.5f * (ridges(x / 11.0f, z / 11.0f, 75, 5) - 0.45f);
}

const std::vector<MountainObstacle>& mountainObstacles()
{
    static const std::vector<MountainObstacle> obstacles = []
    {
        std::vector<MountainObstacle> all;
        for (const Boulder& boulder : boulders)
        {
            all.push_back({boulder.middle, std::max(boulder.half.x, boulder.half.z) + 0.35f});
        }
        for (const glm::vec2& cairn : cairns)
        {
            all.push_back({cairn, 0.65f});
        }
        return all;
    }();
    return obstacles;
}

MountainMeshes makeMountainMeshes()
{
    MountainMeshes meshes;
    std::future<MeshData> peaks = std::async(std::launch::async, makePeaks);
    meshes.land = makeLand();
    addThings(meshes);
    meshes.peaks = peaks.get();
    return meshes;
}

std::vector<float> makeCloudMap()
{
    std::mt19937 random(21);
    std::uniform_real_distribution<float> angles(0.0f, glm::two_pi<float>());
    std::uniform_real_distribution<float> part(0.0f, 1.0f);
    std::vector<glm::vec2> ways;
    std::vector<glm::vec3> heads;
    for (int i = 0; i < 4099; ++i)
    {
        const float angle = angles(random);
        ways.emplace_back(std::cos(angle), std::sin(angle));
        heads.emplace_back(part(random), part(random), part(random));
    }

    // Round heads with sharp folds in between, in many sizes.
    std::vector<float> map;
    map.reserve(static_cast<std::size_t>(cloudMapSize) * cloudMapSize);
    for (int y = 0; y < cloudMapSize; ++y)
    {
        for (int x = 0; x < cloudMapSize; ++x)
        {
            const glm::vec2 place = (glm::vec2(x, y) + 0.5f) / static_cast<float>(cloudMapSize);
            float sum = 0.30f + 0.62f * repeatingNoise(4.0f * place.x, 4.0f * place.y, 4, ways) + 0.30f * repeatingNoise(9.0f * place.x, 9.0f * place.y, 9, ways);
            float share = 0.30f;
            for (const int cells : {7, 17, 41, 97})
            {
                sum += share * roundHeads(static_cast<float>(cells) * place, cells, heads);
                share *= 0.50f;
            }
            map.push_back(std::clamp(sum, 0.0f, 1.0f));
        }
    }
    return map;
}

} // namespace engine
