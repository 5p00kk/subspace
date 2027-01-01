#include "engine/objects/moon.hpp"

#include "engine/objects/ground.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <future>
#include <random>

namespace engine
{

namespace
{

struct Crater
{
    glm::vec2 middle;
    float radius;
};

const float craterReach = 1.9f;  // how far the raised ground around a crater goes, in radii

std::vector<Crater> makeCraters()
{
    // Three big ones that we see from the start.
    std::vector<Crater> craters = {{{-5.2f, -6.0f}, 3.1f}, {{7.0f, -10.0f}, 4.4f}, {{-10.5f, 5.0f}, 3.6f}};

    const glm::vec2 plant(0.0f);
    const glm::vec2 terminal(3.9f, 2.2f);  // must match terminalPlace()
    std::mt19937 random(11);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    const std::size_t count = 75;
    while (craters.size() < count)
    {
        const float angle = between(0.0f, glm::two_pi<float>());
        const float distance = 40.0f * std::sqrt(between(0.0f, 1.0f));
        const glm::vec2 middle = distance * glm::vec2(std::cos(angle), std::sin(angle));
        const float radius = std::min(0.75f * std::pow(between(0.02f, 1.0f), -0.5f), 4.5f);  // mostly small ones

        // The plant and the terminal need level ground.
        const float free = craterReach * radius + 0.6f;
        if (glm::distance(middle, plant) > free && glm::distance(middle, terminal) > free)
        {
            craters.push_back({middle, radius});
        }
    }
    return craters;
}

// A bowl with a raised rim, which slopes down gently outside. "r" is in radii.
float craterHeight(float r, float radius)
{
    const float depth = std::min(0.30f * radius, 0.80f);
    const float rim = std::min(0.10f * radius, 0.26f);
    const float bowl = glm::mix(-depth, rim, r * r * glm::mix(0.6f, 1.0f, r * r));
    const float left = (craterReach - r) / (craterReach - 1.0f);
    const float outside = rim * left * left * left;

    // The lower of the two, but worn where they meet. The squares of the floor cannot show a sharp rim.
    const float worn = 0.9f * (depth + rim) / std::max(radius, 1.5f);
    const float blend = std::max(worn - std::abs(bowl - outside), 0.0f) / worn;
    return std::min(bowl, outside) - 0.25f * worn * blend * blend;
}

float randomAt(int x, int y, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(z) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
}

// Smooth noise from -1 to 1.
float noise(const glm::vec3& place)
{
    const glm::vec3 cell = glm::floor(place);
    const glm::vec3 part = place - cell;
    const glm::vec3 blend = part * part * (3.0f - 2.0f * part);
    const int x = static_cast<int>(cell.x);
    const int y = static_cast<int>(cell.y);
    const int z = static_cast<int>(cell.z);
    const auto row = [&](int dy, int dz)
    {
        return glm::mix(randomAt(x, y + dy, z + dz), randomAt(x + 1, y + dy, z + dz), blend.x);
    };
    return 2.0f * glm::mix(glm::mix(row(0, 0), row(1, 0), blend.y), glm::mix(row(0, 1), row(1, 1), blend.y), blend.z) - 1.0f;
}

// Narrow lines where the noise goes through zero, from 0 to 1.
float creases(const glm::vec3& place, float sharp)
{
    return std::pow(1.0f - std::abs(noise(place)), sharp);
}

// A block that is broken along flat cracks, as large as its stretch.
class Block
{
public:
    Block(std::mt19937& random, const glm::vec3& halfSize, int cracks)
        : stretch(halfSize)
    {
        const auto between = [&random](float low, float high)
        {
            return std::uniform_real_distribution<float>(low, high)(random);
        };
        for (int i = 0; i < cracks; ++i)
        {
            // The golden angle spreads them well, and chance makes them uneven.
            const float y = std::clamp(1.0f - 2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(cracks) + between(-0.15f, 0.15f), -1.0f, 1.0f);
            const float angle = 2.39996f * static_cast<float>(i) + between(-0.5f, 0.5f);
            const float r = std::sqrt(1.0f - y * y);
            cuts.push_back({r * std::cos(angle), y, r * std::sin(angle), between(0.66f, 0.98f)});
        }
    }

    // About how far a place is from its surface, negative inside.
    float distance(const glm::vec3& place) const
    {
        const glm::vec3 p = place / stretch;
        const float soft = 0.07f;  // worn edges
        float most = glm::length(p) - 1.05f;
        for (const glm::vec4& cut : cuts)
        {
            const float here = glm::dot(p, glm::vec3(cut)) - cut.w;
            const float blend = std::max(soft - std::abs(most - here), 0.0f) / soft;
            most = std::max(most, here) + 0.25f * soft * blend * blend;
        }
        return most * std::min({stretch.x, stretch.y, stretch.z});
    }

    // How far its surface is in a direction.
    float radius(const glm::vec3& direction) const
    {
        float nearest = 1.05f / glm::length(direction / stretch);
        for (const glm::vec4& cut : cuts)
        {
            const float facing = glm::dot(direction / stretch, glm::vec3(cut));
            nearest = facing > 1e-3f ? std::min(nearest, cut.w / facing) : nearest;
        }
        return nearest;
    }

private:
    glm::vec3 stretch;
    std::vector<glm::vec4> cuts;
};

class StoneShape
{
public:
    explicit StoneShape(const MoonStone& which)
        : stone(which),
          random(static_cast<unsigned>(which.seed)),
          shift(17.3f * static_cast<float>(which.seed), 5.1f, 9.7f * static_cast<float>(which.seed)),
          lean(0.20f * which.neck * glm::vec2(between(-1.0f, 1.0f), between(-1.0f, 1.0f))),
          capSize(which.cap * glm::vec3(between(0.90f, 1.12f), isTower() ? between(0.50f, 0.66f) : between(0.72f, 0.95f), between(0.90f, 1.12f))),
          cap(random, capSize, 17)
    {
        capMiddle = isTower() ? glm::vec3(axisAt(stone.height).x, stone.height + 0.52f * capSize.y, axisAt(stone.height).y)
                              : glm::vec3(0.0f, 0.22f * capSize.y, 0.0f);
    }

    bool isTower() const
    {
        return stone.height > 0.0f;
    }

    // Never more than the true distance. "hard" becomes 1 at the boulder.
    float distance(const glm::vec3& place, float& hard) const
    {
        const glm::vec3 p = place + shift;
        const float rough = 0.085f * noise(1.9f * p) + 0.045f * noise(4.7f * p) + 0.018f * noise(11.0f * p);

        const float chips = 0.05f * std::min(1.0f, stone.cap) * creases(2.6f * p / std::max(stone.cap, 0.5f), 4.0f);
        const float boulder = cap.distance(place - capMiddle) + chips - 0.55f * rough * std::min(1.0f, stone.cap);
        hard = 1.0f;
        if (!isTower())
        {
            return 0.75f * boulder;
        }
        const float tower = towerDistance(place, p, rough);
        hard = glm::smoothstep(-0.06f, 0.06f, tower - boulder);
        const float soft = 0.05f;
        const float blend = std::max(soft - std::abs(tower - boulder), 0.0f) / soft;
        return 0.65f * (std::min(tower, boulder) - 0.25f * soft * blend * blend);
    }

    glm::vec3 low() const
    {
        const float wide = (isTower() ? 1.35f * stone.foot : 1.15f * std::max(capSize.x, capSize.z)) + 0.35f;
        return {-wide, isTower() ? -1.1f : -1.1f * capSize.y, -wide};
    }

    glm::vec3 high() const
    {
        return {-low().x, capMiddle.y + 1.15f * capSize.y + 0.2f, -low().z};
    }

private:
    float between(float from, float to)
    {
        return std::uniform_real_distribution<float>(from, to)(random);
    }

    // No tower is quite straight.
    glm::vec2 axisAt(float y) const
    {
        const float part = std::clamp(y / stone.height, 0.0f, 1.2f);
        return lean * part * part + 0.09f * stone.neck * glm::vec2(noise({0.55f * y, shift.x, 1.0f}), noise({0.55f * y, shift.x, 8.0f})) * part;
    }

    float towerDistance(const glm::vec3& place, const glm::vec3& p, float rough) const
    {
        const float part = std::clamp(place.y / stone.height, 0.0f, 1.0f);
        const glm::vec2 away = glm::vec2(place.x, place.z) - axisAt(place.y);
        const float r = glm::length(away);
        const glm::vec2 side = away / std::max(r, 1e-4f);

        // Wide at the foot, and a narrow neck below the boulder.
        float radius = stone.neck + (stone.foot - stone.neck) * std::pow(1.0f - part, 1.55f);
        radius -= 0.14f * stone.neck * glm::smoothstep(0.84f, 0.98f, part);
        radius += 0.35f * std::max(-place.y, 0.0f);

        // Rain that no longer falls has cut grooves from top to bottom.
        const float fade = 1.0f - 0.65f * glm::smoothstep(0.55f, 1.0f, part);
        const glm::vec3 around(2.1f * side.x + shift.x, 0.20f * place.y, 2.1f * side.y);
        radius *= 1.0f - fade * (0.20f * creases(around, 5.0f) + 0.075f * creases(2.7f * around + 4.0f, 4.0f));

        // Layers of ash, some harder than others, stand out as ledges.
        const float level = place.y + 0.16f * noise(0.7f * p);
        const float ledge = std::tanh(5.0f * noise({1.35f * level, shift.z, 2.0f}));
        radius += 0.055f * std::min(radius, 1.0f) * ledge + 0.016f * noise({8.5f * level, shift.z, 5.0f});

        float distance = std::max(r - radius - rough, place.y - stone.height);
        return stone.windows ? std::max(distance, -windowDistance(place)) : distance;
    }

    // Openings that somebody cut into it. They look towards where we start.
    float windowDistance(const glm::vec3& place) const
    {
        const glm::vec2 toStart = glm::normalize(glm::vec2(0.0f, 7.0f) - stone.middle);
        const float ahead = glm::dot(glm::vec2(place.x, place.z), toStart);
        const float aside = glm::dot(glm::vec2(place.x, place.z), glm::vec2(-toStart.y, toStart.x));
        const auto opening = [&](float x, float y, float wide, float high)
        {
            // A box with a round top, which goes deep inside.
            const glm::vec2 q(std::abs(aside - x) - wide, place.y > y + high - wide ? 0.0f : y - high - place.y);
            const float arch = glm::length(glm::vec2(aside - x, std::max(place.y - (y + high - wide), 0.0f))) - wide;
            return std::max({arch, q.x, q.y, 0.10f * stone.foot - ahead});
        };
        const float h = stone.height;
        return std::min({opening(0.05f, 0.11f * h, 0.26f, 0.52f), opening(-0.42f, 0.34f * h, 0.13f, 0.20f),
                         opening(0.30f, 0.37f * h, 0.13f, 0.20f), opening(0.02f, 0.57f * h, 0.11f, 0.17f)});
    }

    const MoonStone stone;
    std::mt19937 random;
    glm::vec3 shift;
    glm::vec2 lean;
    glm::vec3 capSize;
    Block cap;
    glm::vec3 capMiddle{0.0f};
};

// Joins the rows of a grid, "width" vertices each, into triangles.
void joinRows(MeshData& mesh, std::uint32_t first, std::uint32_t rows, std::uint32_t width, bool flip)
{
    for (std::uint32_t row = 0; row + 1 < rows; ++row)
    {
        for (std::uint32_t i = 0; i < width; ++i)
        {
            const std::uint32_t next = (i + 1) % width;  // all the way around
            const std::uint32_t a = first + row * width + i;
            const std::uint32_t b = first + row * width + next;
            const std::uint32_t c = a + width;
            const std::uint32_t d = b + width;
            if (flip)
            {
                mesh.triangles.insert(mesh.triangles.end(), {a, c, b, b, c, d});
            }
            else
            {
                mesh.triangles.insert(mesh.triangles.end(), {a, b, c, b, d, c});
            }
        }
    }
}

// Every vertex faces the way that the triangles around it do on average.
void faceTriangles(MeshData& mesh, std::size_t firstVertex, std::size_t firstIndex)
{
    for (std::size_t i = firstIndex; i < mesh.triangles.size(); i += 3)
    {
        MeshVertex& a = mesh.vertices[mesh.triangles[i]];
        MeshVertex& b = mesh.vertices[mesh.triangles[i + 1]];
        MeshVertex& c = mesh.vertices[mesh.triangles[i + 2]];
        const glm::vec3 facing = glm::cross(b.position - a.position, c.position - a.position);
        a.normal += facing;
        b.normal += facing;
        c.normal += facing;
    }
    for (std::size_t i = firstVertex; i < mesh.vertices.size(); ++i)
    {
        glm::vec3& normal = mesh.vertices[i].normal;
        const float size = glm::length(normal);
        normal = size > 1e-12f ? normal / size : glm::vec3(0.0f, 1.0f, 0.0f);
    }
}

} // namespace

const std::vector<MoonStone>& moonStones()
{
    // Only two towers can be reached, and the view towards the sun stays open.
    static const std::vector<MoonStone> stones = {
        {{-15.0f, 14.5f}, 7.4f, 2.00f, 0.78f, 1.34f, 3},
        {{12.5f, -15.5f}, 8.6f, 2.15f, 0.86f, 1.50f, 7, true},

        // Boulders that fell down when their towers were gone.
        {{-12.4f, 17.6f}, 0.0f, 0.0f, 0.0f, 0.95f, 41},
        {{9.3f, -13.9f}, 0.0f, 0.0f, 0.0f, 1.15f, 43},
        {{11.1f, 3.4f}, 0.0f, 0.0f, 0.0f, 0.80f, 44},
        {{-4.6f, 1.6f}, 0.0f, 0.0f, 0.0f, 0.62f, 45},
        {{6.4f, 15.5f}, 0.0f, 0.0f, 0.0f, 1.35f, 46},
        {{-11.6f, 12.6f}, 0.0f, 0.0f, 0.0f, 0.70f, 47},
        {{2.2f, -19.5f}, 0.0f, 0.0f, 0.0f, 1.25f, 48},
    };
    return stones;
}

float groundBelow(const MoonStone& stone)
{
    return moonLandHeight(stone.middle.x, stone.middle.y);
}

float roomFor(const MoonStone& stone)
{
    return 0.35f + (stone.height > 0.0f ? 0.92f * stone.foot : 1.02f * stone.cap);
}

float moonGround(float x, float z)
{
    static const std::vector<Crater> craters = makeCraters();
    float height = 0.28f * groundHeight(0.8f * x + 5.0f, 0.8f * z - 9.0f);
    height += 0.16f * perlin(x / 2.6f, z / 2.6f, 21) + 0.07f * perlin(x / 1.1f, z / 1.1f, 22);  // rough all over

    // Old craters are not round any more.
    const glm::vec2 pushed(x + 0.9f * perlin(x / 2.3f, z / 2.3f, 23) + 0.35f * perlin(x / 0.9f, z / 0.9f, 24),
                           z + 0.9f * perlin(x / 2.3f, z / 2.3f, 25) + 0.35f * perlin(x / 0.9f, z / 0.9f, 26));
    for (const Crater& crater : craters)
    {
        const glm::vec2 away = pushed - crater.middle;
        const float reach = craterReach * crater.radius;
        const float squared = glm::dot(away, away);
        if (squared < reach * reach)
        {
            height += craterHeight(std::sqrt(squared) / crater.radius, crater.radius);
        }
    }

    // What wore off a tower lies around its foot.
    for (const MoonStone& stone : moonStones())
    {
        const float foot = stone.height > 0.0f ? stone.foot : 0.6f * stone.cap;
        const float away = glm::distance(pushed, stone.middle) / foot;
        height += 0.20f * foot * (1.0f - glm::smoothstep(0.7f, 2.1f, away));
    }

    // Where craters overlap it must still fit between the limits in ground.glsl.
    const float most = 0.94f;
    return most * std::tanh(height / most);
}

float moonLandHeight(float x, float z)
{
    const float r = std::sqrt(x * x + z * z);
    const float rise = glm::smoothstep(35.0f, 74.0f, r);
    if (rise <= 0.0f)
    {
        return moonGround(x, z);
    }

    // Worn mountains with a few sharp ridges.
    const float wide = 0.5f + 0.7f * perlin(x / 23.0f, z / 23.0f, 61);
    const float ridge = 1.0f - 1.6f * std::abs(perlin(x / 15.0f + 0.3f * wide, z / 15.0f, 62));
    const float small = 1.0f - 1.6f * std::abs(perlin(x / 5.5f, z / 5.5f, 63));
    const float rough = perlin(x / 2.1f, z / 2.1f, 64) + 0.5f * perlin(x / 0.95f, z / 0.95f, 65);
    const float mountains = 1.2f + 5.2f * wide * ridge * ridge + 1.5f * wide * small + 0.28f * rough;
    return moonGround(x, z) + rise * mountains;
}

MeshData makeMoonStone(const MoonStone& stone, float detail)
{
    const StoneShape shape(stone);
    MeshData mesh = meshFromShape([&shape](const glm::vec3& place)
    {
        float hard = 0.0f;
        return shape.distance(place, hard);
    }, shape.low(), shape.high(), detail);

    // How open a place is: whether there is stone or ground a little way in front of it.
    for (MeshVertex& vertex : mesh.vertices)
    {
        float hard = 0.0f;
        shape.distance(vertex.position, vertex.u);
        float closed = 0.0f;
        float weight = 0.42f;
        for (const float way : {0.10f, 0.25f, 0.60f, 1.30f})
        {
            const glm::vec3 there = vertex.position + way * vertex.normal;
            const float free = std::min(shape.distance(there, hard) / 0.65f, there.y + 0.05f);
            closed += weight * std::clamp(1.0f - free / way, 0.0f, 1.0f);
            weight *= 0.72f;
        }
        vertex.v = std::clamp(1.0f - closed, 0.06f, 1.0f);
    }
    return mesh;
}

MeshData makeMoonRubble()
{
    std::mt19937 random(5);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    const std::vector<MoonStone>& stones = moonStones();
    MeshData mesh;
    const int count = 1500;
    for (int i = 0; i < count; ++i)
    {
        // Most lie near the big ones, which they broke off.
        const bool near = between(0.0f, 1.0f) < 0.55f;
        const float angle = between(0.0f, glm::two_pi<float>());
        const glm::vec2 side(std::cos(angle), std::sin(angle));
        glm::vec2 place = 31.0f * std::sqrt(between(0.0f, 1.0f)) * side;
        if (near)
        {
            const MoonStone& stone = stones[random() % stones.size()];
            const float foot = stone.height > 0.0f ? stone.foot : 0.8f * stone.cap;
            place = stone.middle + foot * (0.9f + 1.7f * std::pow(between(0.0f, 1.0f), 1.8f)) * side;
        }
        if (glm::length(place) < 0.7f || glm::length(place) > 62.0f)
        {
            continue;
        }

        const float size = 0.022f + 0.20f * std::pow(between(0.0f, 1.0f), near ? 4.5f : 7.0f);
        const Block block(random, size * glm::vec3(between(0.8f, 1.4f), between(0.55f, 0.95f), between(0.8f, 1.4f)), 12);
        const glm::vec3 middle(place.x, moonLandHeight(place.x, place.y) + 0.18f * size, place.y);
        const std::uint32_t around = size > 0.09f ? 22 : 11;
        const std::uint32_t rows = size > 0.09f ? 13 : 7;
        const std::size_t firstVertex = mesh.vertices.size();
        const std::size_t firstIndex = mesh.triangles.size();
        for (std::uint32_t row = 0; row < rows; ++row)
        {
            const float up = glm::mix(-0.75f, glm::half_pi<float>() - 0.01f, static_cast<float>(row) / static_cast<float>(rows - 1));
            for (std::uint32_t k = 0; k < around; ++k)
            {
                const float across = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(around);
                const glm::vec3 direction(std::cos(up) * std::cos(across), std::sin(up), std::cos(up) * std::sin(across));
                const float radius = block.radius(direction) * (1.0f + 0.07f * noise(3.5f * direction + static_cast<float>(i)));
                const float open = glm::smoothstep(-0.7f, 0.5f, up);
                mesh.vertices.push_back({middle + radius * direction, 0.35f + 0.65f * open, glm::vec3(0.0f), between(0.15f, 0.60f)});
            }
        }
        joinRows(mesh, static_cast<std::uint32_t>(firstVertex), rows, around, true);
        faceTriangles(mesh, firstVertex, firstIndex);

        // One kind of stone each.
        const float hard = between(0.0f, 1.0f) * between(0.0f, 1.0f);
        for (std::size_t k = firstVertex; k < mesh.vertices.size(); ++k)
        {
            mesh.vertices[k].u = hard;
        }
    }
    return mesh;
}

MeshData makeMoonLand()
{
    // Rings around the middle, close together where we can go and wider apart in the mountains.
    std::vector<float> rings;
    float step = 0.12f;
    for (float r = 0.03f; r < moonLandReach; r += step)
    {
        rings.push_back(r);
        step *= r > moonReach ? 1.035f : 1.0f;
    }
    const std::uint32_t around = 1000;
    MeshData mesh;
    mesh.vertices.reserve(rings.size() * around);
    for (const float r : rings)
    {
        for (std::uint32_t i = 0; i < around; ++i)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(around);
            const glm::vec2 place = r * glm::vec2(std::cos(angle), std::sin(angle));
            float open = 1.0f;
            for (const MoonStone& stone : moonStones())
            {
                // Close to a wall half of the sky is hidden.
                const float foot = stone.height > 0.0f ? stone.foot : 0.9f * stone.cap;
                const float gap = std::max(glm::distance(place, stone.middle) - foot, 0.0f);
                open *= 1.0f - 0.55f * std::exp(-2.2f * gap / std::sqrt(foot));
            }
            mesh.vertices.push_back({{place.x, moonLandHeight(place.x, place.y), place.y}, open, glm::vec3(0.0f), 0.0f});
        }
    }
    joinRows(mesh, 0, static_cast<std::uint32_t>(rings.size()), around, false);
    faceTriangles(mesh, 0, 0);
    if (mesh.vertices[50 * around].normal.y < 0.0f)
    {
        for (MeshVertex& vertex : mesh.vertices)
        {
            vertex.normal = -vertex.normal;
        }
    }
    return mesh;
}

void addFarTowers(MeshData& mesh)
{
    // A few shapes, used again and again. Nobody gets close enough to notice.
    std::vector<MeshData> shapes;
    std::vector<float> feet;
    for (const MoonStone& shape : {MoonStone{{}, 10.5f, 2.9f, 1.15f, 1.95f, 31}, MoonStone{{}, 9.0f, 2.6f, 1.00f, 1.75f, 33},
                                   MoonStone{{}, 12.5f, 3.1f, 1.10f, 1.85f, 35}, MoonStone{{}, 6.5f, 2.1f, 0.80f, 1.35f, 36},
                                   MoonStone{{}, 7.8f, 2.7f, 0.95f, 1.50f, 38}, MoonStone{{}, 5.2f, 1.8f, 0.70f, 1.25f, 39}})
    {
        shapes.push_back(makeMoonStone(shape, 0.38f));
        feet.push_back(shape.foot);
    }

    std::mt19937 random(11);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    const glm::vec2 toSun = glm::normalize(glm::vec2(-0.34f, -1.0f));
    std::vector<glm::vec2> taken;
    int behind = 0;
    const int groups = 16;
    for (int group = 0; group < groups; ++group)
    {
        const float angle = glm::two_pi<float>() * (static_cast<float>(group) + between(-0.35f, 0.35f)) / static_cast<float>(groups);
        const glm::vec2 middle = between(62.0f, 82.0f) * glm::vec2(std::cos(angle), std::sin(angle));
        const int count = static_cast<int>(between(2.0f, 5.0f));
        for (int i = 0; i < count; ++i)
        {
            const glm::vec2 place = middle + glm::vec2(between(-10.0f, 10.0f), between(-10.0f, 10.0f));
            const float away = glm::length(place);
            bool free = away > 56.0f && away < 90.0f && glm::dot(place / away, toSun) < 0.991f;  // leaves the sun alone
            for (const glm::vec2& other : taken)
            {
                free = free && glm::distance(place, other) > 3.2f;
            }
            if (!free)
            {
                continue;
            }
            taken.push_back(place);

            // As low as the lowest ground around its foot, so that it never hangs over a slope.
            const std::size_t kind = random() % shapes.size();
            const float size = between(0.45f, 0.85f);
            const float foot = 0.9f * size * feet[kind];
            float ground = moonLandHeight(place.x, place.y);
            for (int k = 0; k < 8; ++k)
            {
                const float side = glm::quarter_pi<float>() * static_cast<float>(k);
                ground = std::min(ground, moonLandHeight(place.x + foot * std::cos(side), place.y + foot * std::sin(side)));
            }
            const float turn = between(0.0f, glm::two_pi<float>());
            if (place.y > 0.0f && ++behind % 3 == 0)
            {
                continue;  // fewer behind us when we arrive
            }
            const auto turned = [c = std::cos(turn), s = std::sin(turn)](const glm::vec3& p)
            {
                return glm::vec3(c * p.x + s * p.z, p.y, c * p.z - s * p.x);
            };
            const std::uint32_t first = static_cast<std::uint32_t>(mesh.vertices.size());
            for (MeshVertex vertex : shapes[kind].vertices)
            {
                vertex.position = size * turned(vertex.position) + glm::vec3(place.x, ground + 0.3f, place.y);
                vertex.normal = turned(vertex.normal);
                mesh.vertices.push_back(vertex);
            }
            for (const std::uint32_t corner : shapes[kind].triangles)
            {
                mesh.triangles.push_back(first + corner);
            }
        }
    }
}

MoonMeshes makeMoonMeshes()
{
    // Three threads, so that there is something left for drawing.
    MoonMeshes meshes;
    std::future<void> ground = std::async(std::launch::async, [&meshes]
    {
        meshes.land = makeMoonLand();
        meshes.rubble = makeMoonRubble();
        addFarTowers(meshes.rubble);
    });
    const std::vector<MoonStone>& stones = moonStones();
    meshes.stones.resize(stones.size());
    std::future<void> half = std::async(std::launch::async, [&meshes, &stones]
    {
        for (std::size_t i = 0; i < stones.size(); i += 2)
        {
            meshes.stones[i] = makeMoonStone(stones[i], stones[i].height > 0.0f ? 0.055f : 0.035f * std::max(1.0f, stones[i].cap));
        }
    });
    for (std::size_t i = 1; i < stones.size(); i += 2)
    {
        meshes.stones[i] = makeMoonStone(stones[i], stones[i].height > 0.0f ? 0.055f : 0.035f * std::max(1.0f, stones[i].cap));
    }
    half.get();
    ground.get();
    return meshes;
}

} // namespace engine
