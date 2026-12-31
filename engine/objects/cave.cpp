#include "engine/objects/cave.hpp"

#include "engine/objects/leaf.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace engine
{

// All of these must match cave.glsl.
static const float roofHeight = 10.0f;
static const float aimHeight = 2.0f;  // where the middle of the light meets the plant
static const float holeSize = 3.3f;

static const float rock = 11.0f;  // as u

glm::vec3 caveSun()
{
    return glm::normalize(glm::vec3(-0.30f, 0.75f, -0.72f));
}

float caveGround(float x, float z)
{
    const float r = std::sqrt(x * x + z * z);
    return 0.10f * std::sin(0.8f * x + 0.5f * z + 1.0f) + 0.08f * std::sin(-0.6f * x + 1.1f * z) + 0.04f * std::sin(2.3f * x - 1.7f * z + 2.0f) +
           0.35f * std::exp(-r * r / 7.0f) + 0.035f * std::pow(std::max(r - 9.0f, 0.0f), 1.5f);
}

// The hole is not quite round.
static float holeRadius(float angle)
{
    return holeSize * (1.0f + 0.12f * std::sin(2.0f * angle + 1.0f) + 0.10f * std::sin(3.0f * angle + 0.5f) + 0.06f * std::sin(7.0f * angle) +
                       0.03f * std::sin(13.0f * angle + 2.0f));
}

// Which of the straight lines of light a place is on: where that line crosses the height of the
// plant's middle. See cave.glsl, which this must match.
static glm::vec2 throughHole(Geometry geometry, const glm::vec3& place)
{
    const glm::dvec4 point = translation(geometry, glm::dvec3(0.0, -static_cast<double>(aimHeight), 0.0)) * placeOnFloor(geometry, glm::dvec3(place))[3];
    const glm::dvec3 sun(caveSun());
    const double along = glm::dot(glm::dvec3(point), sun);
    glm::dvec3 beside = glm::dvec3(point) - along * sun;
    if (geometry == Geometry::Hyperbolic)
    {
        beside /= std::sqrt(1.0 + along * along);
        const double size = std::max(glm::length(beside), 1e-9);
        beside *= std::asinh(size) / size / radiiPerUnit();
    }
    return glm::vec2(glm::dvec2(beside.x, beside.z) - glm::dvec2(sun.x, sun.z) / sun.y * beside.y);
}

// Where one of these lines meets the roof, seen from above.
static glm::vec2 onRoof(Geometry geometry, const glm::vec2& line)
{
    glm::vec2 place(0.0f);
    for (int i = 0; i < 60; ++i)
    {
        place += 0.7f * (line - throughHole(geometry, {place.x, roofHeight, place.y}));
    }
    return place;
}

// Whether something here would stand in the light that falls through the hole.
static bool isInLight(Geometry geometry, const glm::vec3& place)
{
    return glm::length(throughHole(geometry, place)) < 1.3f * holeSize;
}

// Lumps of all sizes, between about -1 and 1.
static float lumps(float x, float z)
{
    return 0.40f * std::sin(0.55f * x + 0.8f * std::sin(0.43f * z)) + 0.35f * std::sin(0.71f * z + 1.1f * std::sin(0.37f * x) + 1.0f) +
           0.18f * std::sin(1.9f * x - 1.3f * z) + 0.14f * std::sin(2.3f * z + 1.7f * x + 2.0f) + 0.07f * std::sin(5.1f * x + 1.2f * std::sin(4.3f * z));
}

static float roofAt(Geometry geometry, float x, float z)
{
    const float away = std::max(glm::length(throughHole(geometry, {x, roofHeight, z})) - holeSize, 0.0f);
    return roofHeight - 0.09f * away + 0.75f * lumps(x, z) * glm::smoothstep(0.0f, 2.5f, away);
}

// A net of points with "columns" around and "rows" along it.
template <typename Place, typename Open>
static void addNet(MeshData& mesh, int rows, int columns, const Place& placeAt, const Open& openAt)
{
    const auto corner = [&](int row, int column)
    {
        const float r = static_cast<float>(row) / static_cast<float>(rows);
        const float c = static_cast<float>(column) / static_cast<float>(columns);
        const float e = 0.004f;
        const glm::vec3 along = placeAt(std::min(r + e, 1.0f), c) - placeAt(std::max(r - e, 0.0f), c);
        const glm::vec3 around = placeAt(r, c + e) - placeAt(r, c - e);
        const glm::vec3 across = glm::cross(along, around);
        const float size = glm::length(across);
        mesh.vertices.push_back({placeAt(r, c), openAt(r), size > 1e-12f ? across / size : glm::vec3(0.0f, 1.0f, 0.0f), rock});
    };
    for (int row = 0; row < rows; ++row)
    {
        for (int column = 0; column < columns; ++column)
        {
            corner(row, column);
            corner(row + 1, column);
            corner(row + 1, column + 1);
            corner(row, column);
            corner(row + 1, column + 1);
            corner(row, column + 1);
        }
    }
}

class Random
{
public:
    explicit Random(unsigned seed)
        : engine(seed)
    {
    }
    float between(float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(engine);
    }

private:
    std::mt19937 engine;
};

// A stone that has grown drop by drop, from its foot to the tip. "blunt" ones stand on the floor.
static void addDripstone(MeshData& mesh, Random& random, const glm::vec3& foot, float length, float radius, bool blunt)
{
    const float turn = random.between(0.0f, 6.28f);
    const float rings = random.between(2.2f, 4.0f);
    const glm::vec2 lean(random.between(-0.05f, 0.05f), random.between(-0.05f, 0.05f));
    const auto placeAt = [&](float along, float around)
    {
        const float angle = glm::two_pi<float>() * around + turn;
        const float body = blunt ? std::sqrt(std::max(1.0f - std::pow(along, 2.6f), 0.0f)) * (1.0f - 0.45f * along) : std::pow(1.0f - along, 0.85f) * (1.0f - 0.35f * along);
        const float skirt = 0.75f * std::exp(-7.0f * along);
        const float bumps = 1.0f + 0.09f * std::sin(rings * length * along * 3.0f + turn) + 0.05f * std::sin(7.1f * rings * along + 2.0f * angle) +
                            0.10f * std::sin(3.0f * angle + 4.0f * along) + 0.06f * std::sin(7.0f * angle - 3.0f * along);
        const float r = radius * (body + skirt) * bumps * (along >= 1.0f ? 0.0f : 1.0f);
        const float up = (blunt ? 1.0f : -1.0f) * length * along;
        return foot + glm::vec3(r * std::cos(angle) + lean.x * length * along, up, r * std::sin(angle) + lean.y * length * along);
    };
    addNet(mesh, blunt ? 14 : 10, 12, placeAt, [](float along) { return 0.35f + 0.65f * glm::smoothstep(0.0f, 0.45f, along); });
}

// From the floor to the ceiling.
static void addColumn(MeshData& mesh, Geometry geometry, Random& random, float x, float z)
{
    const float low = caveGround(x, z) - 0.3f;
    const float high = roofAt(geometry, x, z) + 0.4f;
    const float radius = random.between(0.35f, 0.75f);
    const float turn = random.between(0.0f, 6.28f);
    const auto placeAt = [&](float along, float around)
    {
        const float angle = glm::two_pi<float>() * around + turn;
        const float ends = std::exp(-7.0f * along) + 1.3f * std::exp(-6.0f * (1.0f - along));
        const float bumps = 1.0f + 0.10f * std::sin(26.0f * along + turn) + 0.12f * std::sin(3.0f * angle + 5.0f * along) + 0.07f * std::sin(8.0f * angle - 4.0f * along);
        const float r = radius * (0.7f + ends) * bumps;
        return glm::vec3(x + r * std::cos(angle) + 0.15f * std::sin(3.0f * along + turn), glm::mix(low, high, along), z + r * std::sin(angle));
    };
    addNet(mesh, 26, 18, placeAt, [](float) { return 0.8f; });
}

// A strand of leaves that hangs from the edge of the hole.
static void addVine(MeshData& mesh, Random& random, const glm::vec3& top, float length)
{
    const float turn = random.between(0.0f, 6.28f);
    const float step = 0.10f;
    for (float down = 0.0f; down < length; down += step)
    {
        const float loose = down / 3.0f;
        const glm::vec3 place = top + glm::vec3(0.16f * loose * std::sin(1.9f * down + turn), -down, 0.16f * loose * std::cos(1.6f * down + turn));
        for (int i = 0; i < 2; ++i)
        {
            const float angle = 2.4f * down / step + 3.14f * static_cast<float>(i) + turn;
            const glm::vec3 out(std::cos(angle), 0.0f, std::sin(angle));
            const glm::vec3 direction = glm::normalize(out + glm::vec3(0.0f, random.between(-1.6f, -0.5f), 0.0f));
            const glm::vec3 across = glm::normalize(glm::cross(direction, glm::vec3(out.z, 0.3f, -out.x)));
            const float size = random.between(0.13f, 0.24f) * (1.0f - 0.4f * down / length);
            addLeaf(mesh, {place, direction, across, size, 0.30f * size, static_cast<int>(random.between(0.0f, 15.9f))}, place - out);
        }
    }
}

MeshData makeCave(Geometry geometry)
{
    MeshData mesh;
    Random random(21);

    // The edge of the hole. Finding it takes a while, so do that once for many angles.
    const int angles = 720;
    std::vector<glm::vec2> edge;
    for (int i = 0; i <= angles; ++i)
    {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(angles);
        edge.push_back(onRoof(geometry, holeRadius(angle) * glm::vec2(std::cos(angle), std::sin(angle))));
    }
    const auto edgeAt = [&edge, angles](float angle)
    {
        const float turns = angle / glm::two_pi<float>();
        const float place = (turns - std::floor(turns)) * static_cast<float>(angles);
        const std::size_t index = std::min(static_cast<std::size_t>(place), edge.size() - 2);
        return glm::mix(edge[index], edge[index + 1], place - static_cast<float>(index));
    };

    // The ceiling goes outwards from the edge of the hole, and up from it to the open air.
    const float farthest = 30.0f;
    const auto roof = [&](float along, float around)
    {
        const float angle = glm::two_pi<float>() * around;
        const glm::vec2 place = edgeAt(angle) + farthest * along * along * glm::vec2(std::cos(angle), std::sin(angle));
        return glm::vec3(place.x, roofAt(geometry, place.x, place.y), place.y);
    };
    addNet(mesh, 60, 120, roof, [](float) { return 1.0f; });
    const auto chimney = [&](float along, float around)
    {
        const float angle = glm::two_pi<float>() * around;
        const float rough = 0.12f * std::sin(9.0f * angle + 5.0f * along) + 0.10f * std::sin(5.0f * angle - 7.0f * along + 1.0f) + 0.05f * std::sin(23.0f * angle + 3.0f * along);
        const float out = (1.1f * along + rough) * std::min(6.0f * along, 1.0f);
        const glm::vec2 place = edgeAt(angle) + out * glm::vec2(std::cos(angle), std::sin(angle));
        return glm::vec3(place.x, roofHeight + 2.6f * along, place.y);
    };
    addNet(mesh, 12, 120, chimney, [](float) { return 1.0f; });

    // Close together in some places, and none in others.
    for (int i = 0; i < 900; ++i)
    {
        const float r = 26.0f * std::pow(random.between(0.0f, 1.0f), 0.65f);
        const float angle = random.between(0.0f, 6.28f);
        const float x = r * std::cos(angle);
        const float z = r * std::sin(angle) - 3.0f;
        const float crowd = 0.5f + 0.5f * std::sin(0.9f * x + 1.3f * std::sin(0.7f * z));
        const float size = random.between(0.0f, 1.0f);
        const float length = 0.35f + 1.2f * size + 3.6f * std::pow(size, 5.0f);
        const float top = roofAt(geometry, x, z);
        const bool free = std::hypot(x, z) < caveEnd && glm::length(throughHole(geometry, {x, roofHeight, z})) > 1.22f * holeSize && !isInLight(geometry, {x, top - 1.2f * length, z}) &&
                          !isInLight(geometry, {x, top - 0.5f * length, z});
        if (free && random.between(0.0f, 1.0f) < 0.25f + 0.75f * crowd)
        {
            addDripstone(mesh, random, {x, top + 0.25f, z}, length + 0.25f, 0.07f + 0.10f * length * random.between(0.6f, 1.2f), false);
        }
    }
    for (int i = 0; i < 150; ++i)
    {
        const float r = random.between(caveReach + 0.8f, caveEnd - 1.0f);
        const float angle = random.between(0.0f, 6.28f);
        const float x = r * std::cos(angle);
        const float z = r * std::sin(angle);
        const float size = random.between(0.0f, 1.0f);
        const float length = 0.35f + 0.9f * size + 2.4f * std::pow(size, 5.0f);
        addDripstone(mesh, random, {x, caveGround(x, z) - 0.15f, z}, length + 0.15f, 0.12f + 0.17f * length * random.between(0.7f, 1.2f), true);
    }
    for (int i = 0; i < 9; ++i)
    {
        const float angle = 0.35f + 0.70f * static_cast<float>(i) + random.between(-0.15f, 0.15f);
        const float r = random.between(12.0f, 17.0f);
        const glm::vec2 place = r * glm::vec2(std::cos(angle), std::sin(angle));
        if (glm::length(throughHole(geometry, {place.x, roofHeight, place.y})) > 1.4f * holeSize)
        {
            addColumn(mesh, geometry, random, place.x, place.y);
        }
    }

    for (int i = 0; i < 46; ++i)
    {
        const float angle = random.between(0.0f, 6.28f);
        const float out = random.between(-0.02f, 0.25f);
        const glm::vec2 place = edgeAt(angle) + out * glm::vec2(std::cos(angle), std::sin(angle));
        const float size = random.between(0.0f, 1.0f);
        addVine(mesh, random, {place.x, roofHeight + 0.1f, place.y}, 0.5f + 1.2f * size + 2.2f * std::pow(size, 4.0f));
    }
    return mesh;
}

CaveMap makeCaveMap()
{
    CaveMap map;
    map.size = 256;
    map.reach = 6.0f;  // must match cave.glsl

    // Smooth noise with this many random numbers along each side, which repeats after that.
    Random random(8);
    const int corners = 32;
    std::vector<float> values;
    for (int i = 0; i < corners * corners; ++i)
    {
        values.push_back(random.between(0.0f, 1.0f));
    }
    const auto noiseAt = [&](float x, float y)
    {
        const int cellX = static_cast<int>(x);
        const int cellY = static_cast<int>(y);
        const auto value = [&](int dx, int dy)
        {
            return values[static_cast<std::size_t>((cellY + dy) % corners * corners + (cellX + dx) % corners)];
        };
        const float a = glm::smoothstep(0.0f, 1.0f, x - static_cast<float>(cellX));
        const float b = glm::smoothstep(0.0f, 1.0f, y - static_cast<float>(cellY));
        return glm::mix(glm::mix(value(0, 0), value(1, 0), a), glm::mix(value(0, 1), value(1, 1), a), b);
    };
    for (int iy = 0; iy < map.size; ++iy)
    {
        for (int ix = 0; ix < map.size; ++ix)
        {
            const glm::vec2 part = (glm::vec2(ix, iy) + 0.5f) / static_cast<float>(map.size);
            const glm::vec2 place = (2.0f * part - 1.0f) * map.reach;
            map.cells.emplace_back(glm::length(place) - holeRadius(std::atan2(place.y, place.x)),
                                   noiseAt(corners * part.x, corners * part.y));
        }
    }
    return map;
}

std::vector<float> makeCaveNoise()
{
    Random random(3);
    std::vector<float> values;
    for (int i = 0; i < caveNoiseSize * caveNoiseSize * caveNoiseSize; ++i)
    {
        values.push_back(random.between(0.0f, 1.0f));
    }
    return values;
}

MeshData makeCaveLights(Geometry geometry)
{
    MeshData mesh;
    Random random(5);
    const auto add = [&](const glm::vec3& place, float size)
    {
        const float when = random.between(0.0f, 6.28f);
        const glm::vec2 corners[] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
        for (const glm::vec2& corner : corners)
        {
            mesh.vertices.push_back({place, size, glm::vec3(corner, when), 0.0f});
        }
    };

    // Little groups, on the ceiling and in the dark all around.
    for (int group = 0; group < 74; ++group)
    {
        const float angle = random.between(0.0f, 6.28f);
        const float r = random.between(13.0f, 25.0f);
        const glm::vec2 place = r * glm::vec2(std::cos(angle), std::sin(angle));
        const bool above = random.between(0.0f, 1.0f) < 0.6f;
        const float height = random.between(0.8f, 5.5f);
        const int count = static_cast<int>(random.between(2.0f, 9.0f));
        for (int i = 0; i < count; ++i)
        {
            const float x = place.x + random.between(-1.6f, 1.6f);
            const float z = place.y + random.between(-1.6f, 1.6f);
            const float y = above ? roofAt(geometry, x, z) - random.between(0.05f, 0.7f) : std::max(height + random.between(-0.8f, 0.8f), caveGround(x, z) + 0.2f);
            add({x, y, z}, random.between(0.025f, 0.055f));
        }
    }
    return mesh;
}

} // namespace engine
