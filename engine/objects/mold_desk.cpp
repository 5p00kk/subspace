#include "engine/objects/mold_desk.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine
{

namespace
{

// These must match physarum_desk.frag. Units.
enum Kind
{
    Orange,
    Metal,
    Black,
    Lens,
    Mold,
    RingLight,
    RedLamp,
    Glass,
    Cord,
    CordShadow,
    RadioCase,
    RadioFront,
    RadioKnob,
    WideDesk,
    Machine
};
const float deskTop = 0.90f;
const float dishAlong = 0.04f;  // z of its middle, and of the camera above it
const glm::vec2 dishHalf(0.240f, 0.150f);  // along x and z, the shape of the big screen
const float dishCorner = 0.014f;
const float moldHeight = 0.938f;
const glm::vec3 radioHalf(0.140f, 0.081f, 0.047f);
const glm::vec3 radioPlace(0.87f, 0.858f, 0.20f);
const float radioYaw = -0.30f;  // towards who sits at the computer
const float wideTop = 0.858f;   // the keyboard just fits on it

class DeskBuilder
{
public:
    MeshData mesh;

    void addQuad(const std::array<glm::vec3, 4>& corners, const std::array<glm::vec3, 4>& normals, Kind kind)
    {
        const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::size_t i = 0; i < 4; ++i)
        {
            mesh.vertices.push_back({corners[i], 0.0f, normals[i], static_cast<float>(kind)});
        }
        for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            mesh.triangles.push_back(first + corner);
        }
    }

    // The edges at the top and at the bottom are cut.
    void addBox(const glm::vec3& middle, const glm::vec3& half, float cut, Kind kind)
    {
        const std::array<glm::vec3, 4> rings = {glm::vec3(half.x - cut, -half.y, half.z - cut), glm::vec3(half.x, cut - half.y, half.z),
                                                glm::vec3(half.x, half.y - cut, half.z), glm::vec3(half.x - cut, half.y, half.z - cut)};
        const auto cornerOf = [&](const glm::vec3& ring, int number)
        {
            const float x = number == 1 || number == 2 ? 1.0f : -1.0f;
            const float z = number < 2 ? 1.0f : -1.0f;
            return middle + ring * glm::vec3(x, 1.0f, z);
        };
        const auto addFlat = [&](const std::array<glm::vec3, 4>& corners)
        {
            const glm::vec3 normal = glm::normalize(glm::cross(corners[2] - corners[0], corners[3] - corners[1]));
            addQuad(corners, {normal, normal, normal, normal}, kind);
        };
        for (std::size_t i = 0; i + 1 < rings.size(); ++i)
        {
            for (int side = 0; side < 4; ++side)
            {
                const int next = (side + 1) % 4;
                addFlat({cornerOf(rings[i], side), cornerOf(rings[i], next), cornerOf(rings[i + 1], next), cornerOf(rings[i + 1], side)});
            }
        }
        addFlat({cornerOf(rings[3], 0), cornerOf(rings[3], 1), cornerOf(rings[3], 2), cornerOf(rings[3], 3)});
        addFlat({cornerOf(rings[0], 3), cornerOf(rings[0], 2), cornerOf(rings[0], 1), cornerOf(rings[0], 0)});
    }

    // Turns a line around an upright axis. Its points are how far out and how high they are.
    void addRound(const glm::vec3& foot, const std::vector<glm::vec2>& line, Kind kind, int sides = 48)
    {
        for (std::size_t i = 0; i + 1 < line.size(); ++i)
        {
            const glm::vec2 along = glm::normalize(line[i + 1] - line[i]);
            const glm::vec2 out(along.y, -along.x);
            for (int side = 0; side < sides; ++side)
            {
                const glm::vec3 a = around(side, sides);
                const glm::vec3 b = around(side + 1, sides);
                const auto at = [&](const glm::vec3& way, const glm::vec2& p) { return foot + p.x * way + glm::vec3(0.0f, p.y, 0.0f); };
                const auto normal = [&](const glm::vec3& way) { return out.x * way + glm::vec3(0.0f, out.y, 0.0f); };
                addQuad({at(a, line[i]), at(b, line[i]), at(b, line[i + 1]), at(a, line[i + 1])}, {normal(a), normal(b), normal(b), normal(a)}, kind);
            }
        }
    }

    // The same around a rectangle with round corners. The points of the line are how far outside of it and how high they are.
    void addRounded(const glm::vec3& foot, const glm::vec2& half, float corner, const std::vector<glm::vec2>& line, bool closed, Kind kind)
    {
        const int steps = 6;  // around each corner
        const int count = 4 * (steps + 1);
        const auto wayOf = [&](int number)
        {
            const int i = number % count;
            const float angle = glm::half_pi<float>() * (static_cast<float>(i / (steps + 1)) + static_cast<float>(i % (steps + 1)) / static_cast<float>(steps));
            return glm::vec3(std::sin(angle), 0.0f, std::cos(angle));
        };
        const auto at = [&](int number, const glm::vec2& p)
        {
            const int quarter = number % count / (steps + 1);
            const glm::vec3 middle((quarter < 2 ? 1.0f : -1.0f) * (half.x - corner), p.y, (quarter == 0 || quarter == 3 ? 1.0f : -1.0f) * (half.y - corner));
            return foot + middle + (corner + p.x) * wayOf(number);
        };
        for (int i = 0; i < count; ++i)
        {
            for (std::size_t k = 0; k + 1 < line.size(); ++k)
            {
                const glm::vec2 along = glm::normalize(line[k + 1] - line[k]);
                const auto normal = [&](int number) { return along.y * wayOf(number) - glm::vec3(0.0f, along.x, 0.0f); };
                addQuad({at(i, line[k]), at(i + 1, line[k]), at(i + 1, line[k + 1]), at(i, line[k + 1])}, {normal(i), normal(i + 1), normal(i + 1), normal(i)}, kind);
            }
            if (closed)
            {
                const glm::vec3 top = foot + glm::vec3(0.0f, line.back().y, 0.0f);
                const glm::vec3 up(0.0f, 1.0f, 0.0f);
                addQuad({at(i, line.back()), at(i + 1, line.back()), top, top}, {up, up, up, up}, kind);
            }
        }
    }

    // Flat on the floor below a line. v goes from -1 to 1 across it.
    void addShadow(const std::vector<glm::vec3>& points, float halfWidth)
    {
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const glm::vec3 along = points[std::min(i + 1, points.size() - 1)] - points[i == 0 ? 0 : i - 1];
            const glm::vec3 beside = halfWidth * glm::normalize(glm::vec3(along.z, 0.0f, -along.x) + glm::vec3(1e-6f, 0.0f, 0.0f));
            const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
            for (const float side : {-1.0f, 1.0f})
            {
                glm::vec3 place = points[i] + side * beside;
                place.y = 0.002f;
                // The normal is not needed, so it keeps how high the cord is.
                mesh.vertices.push_back({place, side, glm::vec3(0.0f, points[i].y, 0.0f), static_cast<float>(CordShadow)});
            }
            if (i + 1 < points.size())
            {
                for (const std::uint32_t corner : {0u, 1u, 3u, 0u, 3u, 2u})
                {
                    mesh.triangles.push_back(first + corner);
                }
            }
        }
    }

    void addTube(const std::vector<glm::vec3>& points, float radius, Kind kind)
    {
        const int sides = 10;
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            const auto ringAt = [&](std::size_t number, int side)
            {
                const glm::vec3 before = points[number == 0 ? 0 : number - 1];
                const glm::vec3 after = points[std::min(number + 1, points.size() - 1)];
                const glm::vec3 way = glm::normalize(after - before);
                const glm::vec3 right = glm::normalize(glm::cross(way, std::abs(way.y) > 0.9f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f)));
                const float angle = glm::two_pi<float>() * static_cast<float>(side) / static_cast<float>(sides);
                return std::cos(angle) * right + std::sin(angle) * glm::cross(right, way);
            };
            for (int side = 0; side < sides; ++side)
            {
                const std::array<glm::vec3, 4> normals = {ringAt(i, side), ringAt(i, side + 1), ringAt(i + 1, side + 1), ringAt(i + 1, side)};
                addQuad({points[i] + radius * normals[0], points[i] + radius * normals[1], points[i + 1] + radius * normals[2], points[i + 1] + radius * normals[3]}, normals, kind);
            }
        }
    }

private:
    static glm::vec3 around(int side, int sides)
    {
        const float angle = glm::two_pi<float>() * static_cast<float>(side % sides) / static_cast<float>(sides);
        return {std::sin(angle), 0.0f, std::cos(angle)};
    }
};

// Closed dishes that wait for their turn.
const glm::vec3 spareDishes(-0.395f, deskTop, -0.16f);
const glm::vec2 spareHalf(0.088f, 0.055f);

// At the back of the desk, where the cable of the camera ends and the cords begin.
const glm::vec3 plugBox(0.28f, 0.79f, -0.275f);

const float cordRadius = 0.011f;
const int cords = 6;

// A smooth line through all of the points but the first and the last one.
std::vector<glm::vec3> smoothLine(const std::vector<glm::vec3>& points)
{
    const int steps = 14;
    std::vector<glm::vec3> line;
    for (std::size_t i = 1; i + 2 < points.size(); ++i)
    {
        const glm::vec3 from = 0.5f * (points[i + 1] - points[i - 1]);
        const glm::vec3 to = 0.5f * (points[i + 2] - points[i]);
        for (int k = 0; k < steps; ++k)
        {
            const float t = static_cast<float>(k) / static_cast<float>(steps);
            const float s = t * t * (3.0f - 2.0f * t);
            const float u = 1.0f - t;
            line.push_back((1.0f - s) * points[i] + s * points[i + 1] + t * u * u * from - t * t * u * to);
        }
    }
    line.push_back(points[points.size() - 2]);
    return line;
}

// They hang down behind the desk, lie around on the floor as they fell, and go into the foot of the computer.
std::vector<glm::vec3> cordPath(int number, const glm::mat4& desk, const glm::mat4& computer)
{
    const auto n = static_cast<float>(number);
    const float side = n - 0.5f * static_cast<float>(cords - 1);
    const float low = cordRadius + 0.0025f * n;  // where they cross, one lies on the other
    const auto atDesk = [&](float x, float y, float z) { return glm::vec3(desk * glm::vec4(plugBox.x + x, y, plugBox.z + z, 1.0f)); };
    const auto atComputer = [&](float x, float y, float z) { return glm::vec3(computer * glm::vec4(x, y, z, 1.0f)); };

    std::vector<glm::vec3> points = {atDesk(0.026f * side, 1.0f, 0.0f), atDesk(0.026f * side, plugBox.y - 0.03f, 0.0f), atDesk(0.028f * side, 0.35f, -0.02f - 0.008f * n),
                                     atDesk(0.05f + 0.035f * side, low + 0.02f, -0.07f - 0.02f * n), atDesk(0.24f, low, -0.10f - 0.045f * side)};
    const glm::vec3 from = points.back();
    const glm::vec3 to = atComputer(-0.48f, low, -0.08f + 0.045f * side);
    const glm::vec3 along = to - from;
    const glm::vec3 beside = glm::normalize(glm::vec3(-along.z, 0.0f, along.x));
    const int bends = 5;
    for (int i = 1; i <= bends; ++i)
    {
        const float part = static_cast<float>(i) / static_cast<float>(bends + 1);
        const float sway = 0.30f * std::sin(5.3f * part + 1.9f * n) + 0.12f * std::sin(11.0f * part + 4.1f * n) + 0.07f * side + 0.25f;
        glm::vec3 place = from + part * along + std::sin(glm::pi<float>() * part) * sway * beside;
        place.y = low;
        points.push_back(place);
        if (number == 2 && i == 2)
        {
            // This one is too long, and lies in a loop.
            const glm::vec3 ahead = glm::normalize(along);
            const float size = 0.17f;
            for (const float turn : {0.25f, 0.5f, 0.75f, 1.0f})
            {
                const float angle = glm::two_pi<float>() * turn;
                points.push_back(place + size * (std::sin(angle) + 0.35f * turn) * ahead + size * (1.0f - std::cos(angle)) * beside);
            }
        }
    }
    points.push_back(to);
    points.push_back(atComputer(-0.33f, 0.035f, -0.08f + 0.045f * side));
    points.push_back(atComputer(-0.20f, 0.050f, -0.08f + 0.045f * side));
    points.push_back(atComputer(0.0f, 0.050f, -0.08f + 0.045f * side));
    return smoothLine(points);
}

} // namespace

MeshData makeMoldDesk()
{
    DeskBuilder desk;
    const float half = 0.52f;
    const float deep = 0.30f;
    desk.addBox({0.0f, deskTop - 0.022f, 0.0f}, {half, 0.022f, deep}, 0.007f, Orange);
    desk.addBox({0.0f, deskTop - 0.095f, 0.0f}, {half - 0.05f, 0.05f, deep - 0.05f}, 0.004f, Orange);  // a drawer
    desk.addBox({0.0f, deskTop - 0.095f, deep - 0.045f}, {0.09f, 0.008f, 0.010f}, 0.003f, Black);      // and its handle
    for (const float x : {-1.0f, 1.0f})
    {
        for (const float z : {-1.0f, 1.0f})
        {
            const glm::vec3 foot(x * (half - 0.045f), 0.0f, z * (deep - 0.045f));
            desk.addBox(foot + glm::vec3(0.0f, 0.44f, 0.0f), {0.019f, 0.42f, 0.019f}, 0.003f, Orange);
            desk.addRound(foot, {{0.026f, 0.0f}, {0.026f, 0.022f}, {0.0f, 0.022f}}, Black, 16);
        }
    }
    desk.addBox({0.0f, 0.24f, 0.0f}, {half - 0.03f, 0.010f, deep - 0.03f}, 0.003f, Orange);  // a shelf

    // What the dish stands on, and what grows in it.
    const glm::vec3 dish(0.0f, 0.0f, dishAlong);
    desk.addRounded(dish, dishHalf + 0.030f, 0.030f, {{0.0f, deskTop}, {0.0f, deskTop + 0.014f}, {-0.006f, deskTop + 0.020f}}, true, Black);
    desk.addRounded(dish, dishHalf, dishCorner, {{-0.005f, deskTop + 0.020f}, {-0.005f, moldHeight}}, true, Mold);

    // The stand with the camera.
    const float back = -0.235f;
    const float high = 1.47f;
    desk.addBox({0.0f, deskTop + 0.008f, back}, {0.07f, 0.008f, 0.045f}, 0.003f, Black);
    desk.addTube({{0.0f, deskTop, back}, {0.0f, 1.58f, back}}, 0.013f, Metal);
    desk.addRound({0.0f, 1.58f, back}, {{0.013f, 0.0f}, {0.0f, 0.004f}}, Metal, 16);
    desk.addBox({0.0f, high, back}, {0.028f, 0.030f, 0.028f}, 0.005f, Black);
    desk.addTube({{0.0f, high, back}, {0.0f, high, dishAlong}}, 0.011f, Metal);
    desk.addBox({0.0f, high, dishAlong}, {0.072f, 0.062f, 0.055f}, 0.008f, Orange);
    desk.addRound({0.050f, high + 0.062f, dishAlong + 0.030f}, {{0.007f, 0.0f}, {0.006f, 0.006f}, {0.0f, 0.008f}}, RedLamp, 12);

    // All of this looks down, so the lines go the other way round.
    const glm::vec3 lens(0.0f, 0.0f, dishAlong);
    desk.addRound(lens, {{0.0f, 1.318f}, {0.030f, 1.318f}}, Lens, 32);
    desk.addRound(lens, {{0.030f, 1.318f}, {0.032f, 1.304f}, {0.040f, 1.304f}, {0.042f, 1.345f}, {0.042f, high - 0.060f}}, Black, 32);
    desk.addRound(lens, {{0.050f, 1.322f}, {0.088f, 1.322f}, {0.095f, 1.330f}}, RingLight);
    desk.addRound(lens, {{0.042f, 1.322f}, {0.050f, 1.322f}}, Black);
    desk.addRound(lens, {{0.095f, 1.330f}, {0.095f, 1.342f}, {0.042f, 1.350f}}, Black);

    // Its cable goes along the arm and behind the desk, to where the cords begin.
    desk.addTube({{0.04f, high + 0.02f, 0.0f}, {0.05f, high + 0.06f, -0.08f}, {0.045f, high + 0.05f, -0.17f}, {0.025f, high - 0.05f, back - 0.02f}, {0.02f, 1.20f, back - 0.022f},
                  {0.02f, 0.97f, back - 0.03f}, {0.025f, 0.90f, back - 0.085f}, {0.045f, 0.80f, back - 0.095f}, {0.085f, 0.745f, back - 0.085f}, {0.14f, 0.745f, back - 0.065f},
                  {0.18f, 0.775f, back - 0.048f}, {0.22f, 0.79f, plugBox.z}},
                 0.006f, Black);

    desk.addBox(plugBox, {0.090f, 0.035f, 0.025f}, 0.004f, Black);

    desk.addRounded(spareDishes, spareHalf, 0.010f, {{-0.005f, 0.004f}, {-0.005f, 0.016f}}, true, Mold);
    desk.addRounded(spareDishes, spareHalf, 0.010f, {{-0.005f, 0.030f}, {-0.005f, 0.042f}}, true, Mold);
    return std::move(desk.mesh);
}

MeshData makeComputerDesk()
{
    DeskBuilder desk;
    const glm::vec2 middle = computerDeskMiddle;
    const glm::vec2 half = computerDeskHalf;
    const float left = middle.x - half.x;
    const float right = middle.x + half.x;
    const float back = middle.y - half.y;
    const float front = middle.y + half.y;
    desk.addBox({middle.x, wideTop - 0.022f, middle.y}, {half.x, 0.022f, half.y}, 0.007f, WideDesk);
    desk.addBox({middle.x, 0.62f, back + 0.03f}, {half.x - 0.04f, 0.20f, 0.010f}, 0.003f, WideDesk);  // a panel at the back
    for (const float z : {back + 0.05f, front - 0.05f})
    {
        desk.addBox({left + 0.05f, 0.42f, z}, {0.024f, 0.40f, 0.024f}, 0.003f, WideDesk);
        desk.addRound({left + 0.05f, 0.0f, z}, {{0.032f, 0.0f}, {0.032f, 0.022f}, {0.0f, 0.022f}}, RadioKnob, 16);
    }

    // Three drawers at the right.
    const float wide = 0.21f;
    const float x = right - wide - 0.02f;
    desk.addBox({x, 0.425f, middle.y}, {wide, 0.395f, half.y - 0.05f}, 0.004f, WideDesk);
    desk.addBox({x, 0.015f, middle.y}, {wide - 0.02f, 0.015f, half.y - 0.08f}, 0.002f, RadioKnob);
    for (int i = 0; i < 3; ++i)
    {
        const float y = 0.165f + 0.258f * static_cast<float>(i);
        desk.addBox({x, y, front - 0.045f}, {wide - 0.012f, 0.121f, 0.010f}, 0.004f, WideDesk);
        desk.addBox({x, y + 0.060f, front - 0.030f}, {0.065f, 0.008f, 0.010f}, 0.003f, RadioKnob);
    }

    // What carries the head of the computer, and the machine.
    desk.addBox({0.0f, 0.5f * (wideTop + 0.99f), 0.09f}, {0.21f, 0.5f * (0.99f - wideTop), 0.13f}, 0.004f, RadioKnob);
    desk.addBox({0.0f, 0.29f, -0.08f}, {0.19f, 0.27f, 0.24f}, 0.008f, Machine);
    return std::move(desk.mesh);
}

glm::mat4 moldRadioOnDesk()
{
    return glm::rotate(glm::translate(glm::mat4(1.0f), radioPlace), radioYaw, glm::vec3(0.0f, 1.0f, 0.0f));
}

MeshData makeMoldRadio()
{
    DeskBuilder builder;
    const glm::vec3 middle(0.0f, radioHalf.y, 0.0f);
    builder.addBox(middle, radioHalf, 0.009f, RadioCase);
    const glm::vec3 front = middle + glm::vec3(0.0f, 0.0f, radioHalf.z + 0.001f);
    const glm::vec2 panel(radioHalf.x - 0.010f, radioHalf.y - 0.012f);
    const glm::vec3 ahead(0.0f, 0.0f, 1.0f);
    builder.addQuad({front + glm::vec3(-panel.x, -panel.y, 0.0f), front + glm::vec3(panel.x, -panel.y, 0.0f), front + glm::vec3(panel.x, panel.y, 0.0f), front + glm::vec3(-panel.x, panel.y, 0.0f)},
                    {ahead, ahead, ahead, ahead}, RadioFront);

    // Two knobs on top, and an aerial.
    const float top = 2.0f * radioHalf.y;
    for (const float x : {0.052f, 0.101f})
    {
        builder.addRound({x, top, 0.0f}, {{0.017f, 0.0f}, {0.0155f, 0.016f}, {0.013f, 0.018f}, {0.0f, 0.018f}}, RadioKnob, 24);
    }
    const glm::vec3 aerial(-0.114f, top - 0.005f, -0.028f);
    builder.addTube({aerial, aerial + glm::vec3(-0.058f, 0.305f, -0.026f)}, 0.0028f, RadioKnob);
    builder.addTube({aerial, aerial + glm::vec3(-0.0032f, 0.017f, -0.0014f)}, 0.007f, RadioKnob);
    return std::move(builder.mesh);
}

glm::vec3 moldRadioFront()
{
    return {0.0f, radioHalf.y, radioHalf.z};
}

MeshData makeMoldDeskGlass()
{
    DeskBuilder glass;
    const float foot = deskTop + 0.020f;
    glass.addRounded({0.0f, foot, dishAlong}, dishHalf, dishCorner, {{-0.004f, 0.046f}, {-0.004f, 0.018f}}, false, Glass);  // seen from inside
    glass.addRounded({0.0f, foot, dishAlong}, dishHalf, dishCorner, {{0.0f, 0.0f}, {0.0f, 0.046f}, {-0.004f, 0.046f}}, false, Glass);
    for (const float y : {0.0f, 0.026f})
    {
        glass.addRounded(spareDishes + glm::vec3(0.0f, y, 0.0f), spareHalf, 0.010f, {{0.0f, 0.0f}, {0.0f, 0.024f}}, true, Glass);
    }
    return std::move(glass.mesh);
}

MeshData makeMoldCords(const glm::mat4& desk, const glm::mat4& computer)
{
    DeskBuilder builder;
    for (int i = 0; i < cords; ++i)
    {
        builder.addTube(cordPath(i, desk, computer), cordRadius, Cord);
    }
    return std::move(builder.mesh);
}

MeshData makeMoldCordShadows(const glm::mat4& desk, const glm::mat4& computer)
{
    DeskBuilder builder;
    for (int i = 0; i < cords; ++i)
    {
        builder.addShadow(cordPath(i, desk, computer), 3.2f * cordRadius);
    }
    return std::move(builder.mesh);
}

} // namespace engine
