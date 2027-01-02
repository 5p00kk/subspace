#include "engine/objects/terminal.hpp"

#include "engine/core/geometry.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/leaf.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace engine
{

namespace
{

// These must match terminal.glsl.
const glm::vec3 screenCenter(0.0f, 1.46f, 0.19f);
const float screenHeight = terminalScreenHalf;  // half of it, like the width
const float screenWidth = screenHeight * terminalScreenShape;
const float screenTilt = 0.12f;  // radians, leaning back
const float screenBulge = 0.035f;

// Kinds of surface, kept in u.
const float casing = 20.0f;
const float bezel = 21.0f;
const float keys = 22.0f;
const float steel = 23.0f;
const float rubber = 24.0f;
const float coloured = 25.0f;  // plus the number of the key
const float glass = 30.0f;  // plus the way across, and v is the way up

// From the screen's own frame, with its middle at the origin, to the terminal's.
glm::vec3 tilted(const glm::vec3& v)
{
    const float c = std::cos(screenTilt);
    const float s = std::sin(screenTilt);
    return {v.x, c * v.y + s * v.z, -s * v.y + c * v.z};
}

glm::vec3 onHead(const glm::vec3& place)
{
    return screenCenter + tilted(place);
}

// The same for the shelf with the keyboard. Its z points out of the keys.
const glm::vec3 shelfCenter(0.0f, 0.955f, 0.40f);
const float shelfSlope = 1.12f;  // radians from upright
const glm::vec3 keySize(0.027f, 0.027f, 0.012f);  // half of it

glm::vec3 middleOfKey(int row, int number)
{
    return {0.064f * static_cast<float>(number - 6) + 0.012f * static_cast<float>(row - 2), 0.066f * (static_cast<float>(row) - 1.5f), 0.040f};
}

// The coloured ones are spread among the others, in this order: see aimsAtKey().
struct KeyPlace
{
    int row;
    int number;
};
const std::array<KeyPlace, 5> colouredKeys = {{{3, 1}, {1, 4}, {3, 7}, {1, 9}, {3, 12}}};

glm::vec3 onShelf(const glm::vec3& v)
{
    const float c = std::cos(shelfSlope);
    const float s = std::sin(shelfSlope);
    return shelfCenter + glm::vec3(v.x, c * v.y + s * v.z, -s * v.y + c * v.z);
}

// The cable is plugged into the back of the head.
const glm::vec3 socketCenter(-0.10f, -0.14f, -0.625f);  // like onHead() wants it

// From the plug, in a bow, down into the ground.
std::vector<glm::vec3> cablePath()
{
    const glm::vec3 start = onHead(socketCenter - glm::vec3(0.0f, 0.0f, 0.09f));
    const glm::vec3 out = onHead(socketCenter - glm::vec3(0.0f, 0.02f, 0.42f));
    const glm::vec3 low(-0.32f, 0.50f, -1.05f);
    const glm::vec3 end(-0.16f, -0.10f, -0.62f);
    std::vector<glm::vec3> path;
    for (int i = 0; i <= 22; ++i)
    {
        const float t = static_cast<float>(i) / 22.0f;
        const float u = 1.0f - t;
        path.push_back(u * u * u * start + 3.0f * u * u * t * out + 3.0f * u * t * t * low + t * t * t * end);
    }
    return path;
}

class Builder
{
public:
    MeshData mesh;

    // Corners go around it counterclockwise, seen from outside.
    void addQuad(const std::array<glm::vec3, 4>& corners, float kind)
    {
        const glm::vec3 normal = glm::normalize(glm::cross(corners[2] - corners[0], corners[3] - corners[1]));
        for (const int i : {0, 1, 2, 0, 2, 3})
        {
            mesh.vertices.push_back({corners[static_cast<std::size_t>(i)], 0.0f, normal, kind});
        }
    }

    // A box between two rectangles that face along z. "place" moves every corner.
    struct Rectangle
    {
        float z;
        float width;   // half of them
        float height;
        float y = 0.0f;
    };
    template <typename Place>
    void addSides(const Rectangle& back, const Rectangle& front, float kind, const Place& place, bool inside = false)
    {
        const float x[] = {-1.0f, 1.0f, 1.0f, -1.0f};
        const float y[] = {-1.0f, -1.0f, 1.0f, 1.0f};
        for (int i = 0; i < 4; ++i)
        {
            const int k = (i + 1) % 4;
            const auto corner = [&](const Rectangle& r, int number)
            {
                return place(glm::vec3(x[number] * r.width, r.y + y[number] * r.height, r.z));
            };
            std::array<glm::vec3, 4> corners = {corner(back, i), corner(back, k), corner(front, k), corner(front, i)};
            if (inside)
            {
                std::swap(corners[1], corners[3]);
            }
            addQuad(corners, kind);
        }
    }

    template <typename Place>
    void addFace(const Rectangle& r, float kind, const Place& place, bool facingBack = false)
    {
        std::array<glm::vec3, 4> corners = {
            place(glm::vec3(-r.width, r.y - r.height, r.z)), place(glm::vec3(r.width, r.y - r.height, r.z)),
            place(glm::vec3(r.width, r.y + r.height, r.z)), place(glm::vec3(-r.width, r.y + r.height, r.z))};
        if (facingBack)
        {
            std::swap(corners[1], corners[3]);
        }
        addQuad(corners, kind);
    }

    // A closed box with its front edges cut off.
    template <typename Place>
    void addBox(const glm::vec3& half, float cut, float kind, const Place& place)
    {
        const Rectangle back{-half.z, half.x, half.y};
        const Rectangle middle{half.z - cut, half.x, half.y};
        const Rectangle front{half.z, half.x - cut, half.y - cut};
        addFace(back, kind, place, true);
        addSides(back, middle, kind, place);
        addSides(middle, front, kind, place);
        addFace(front, kind, place);
    }

    void addTube(const std::vector<glm::vec3>& points, float radius, float kind)
    {
        const int sides = 7;
        const auto around = [&](std::size_t i, int side)
        {
            const std::size_t last = points.size() - 1;
            const glm::vec3 along = glm::normalize(points[std::min(i + 1, last)] - points[i == 0 ? 0 : i - 1]);
            const glm::vec3 x = glm::normalize(glm::cross(along, glm::vec3(1.0f, 0.0f, 0.0f)));
            const float angle = glm::two_pi<float>() * static_cast<float>(side) / static_cast<float>(sides);
            return points[i] + radius * (std::cos(angle) * x + std::sin(angle) * glm::cross(along, x));
        };
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            for (int side = 0; side < sides; ++side)
            {
                addQuad({around(i, side), around(i, side + 1), around(i + 1, side + 1), around(i + 1, side)}, kind);
            }
        }
    }
};

// Little leaves that have settled on the case and hang over its edges.
void addWeeds(MeshData& mesh)
{
    std::mt19937 random(11);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    const auto addTuft = [&](const glm::vec3& place, const glm::vec3& out, int count, float size)
    {
        for (int i = 0; i < count; ++i)
        {
            const glm::vec3 lean(between(-0.8f, 0.8f), between(-0.8f, 0.8f), between(-0.8f, 0.8f));
            const glm::vec3 direction = glm::normalize(out + lean);
            const glm::vec3 across = glm::normalize(glm::cross(direction, glm::vec3(0.3f, 0.2f, 1.0f)));
            const float length = size * between(0.6f, 1.3f);
            addLeaf(mesh, {place, direction, across, length, 0.27f * length, static_cast<int>(between(0.0f, 15.9f))},
                    place - out);
        }
    };
    for (int i = 0; i < 15; ++i)
    {
        const float side = between(-1.0f, 1.0f);
        const float x = 0.56f * (side < 0.0f ? -1.0f : 1.0f) * std::pow(std::abs(side), 0.45f);
        addTuft(onHead({x, 0.455f, between(-0.35f, 0.06f)}), glm::vec3(0.4f * x, 0.8f, 0.3f), 4, 0.075f);
    }

    // Two vines down the sides.
    for (const float side : {-1.0f, 1.0f})
    {
        const int length = side < 0.0f ? 17 : 10;
        for (int i = 0; i < length; ++i)
        {
            const float down = 0.05f * static_cast<float>(i);
            const float x = side * (0.585f + 0.008f * std::sin(9.0f * down));
            addTuft(onHead({x, 0.45f - down, 0.03f + 0.05f * std::sin(5.0f * down)}), glm::vec3(side, -0.5f, 0.5f), 2, 0.07f);
        }
    }

    // And around its foot.
    for (int i = 0; i < 22; ++i)
    {
        const float angle = between(0.0f, glm::two_pi<float>());
        const glm::vec3 out(std::cos(angle), 0.0f, std::sin(angle));
        addTuft(glm::vec3(0.24f, 0.0f, 0.20f) * out + glm::vec3(0.0f, 0.06f, -0.08f), 0.7f * out + glm::vec3(0.0f, 0.8f, 0.0f), 3, 0.11f);
    }
}

} // namespace

glm::vec3 besideScreen(const glm::vec3& place)
{
    return onHead(place);
}

std::vector<KeyboardBox> keyboardBoxes()
{
    std::vector<KeyboardBox> boxes;
    const auto addBox = [&boxes](const glm::vec3& middle, const glm::vec3& half, std::optional<int> key)
    {
        KeyboardBox box{{}, key};
        for (std::size_t i = 0; i < box.corners.size(); ++i)
        {
            box.corners[i] = onShelf(middle + half * glm::vec3(i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f));
        }
        boxes.push_back(box);
    };
    addBox(glm::vec3(0.0f), {0.47f, 0.155f, 0.030f}, std::nullopt);
    addBox({0.0f, -0.099f, 0.040f}, {0.20f, keySize.y, keySize.z}, std::nullopt);  // the space bar
    for (int row = 1; row < 4; ++row)
    {
        for (int number = 0; number < 13; ++number)
        {
            std::optional<int> key;
            for (std::size_t k = 0; k < colouredKeys.size(); ++k)
            {
                key = colouredKeys[k].row == row && colouredKeys[k].number == number ? static_cast<int>(k) : key;
            }
            addBox(middleOfKey(row, number), keySize, key);
        }
    }
    return boxes;
}

static MeshData makeCase(bool withColouredKeys, bool withPost = true)
{
    Builder builder;
    using Rectangle = Builder::Rectangle;

    // The head: a deep case that gets narrower behind the tube.
    const Rectangle glassEdge{0.0f, screenWidth, screenHeight};
    const Rectangle inner{0.055f, screenWidth + 0.03f, screenHeight + 0.03f};
    const Rectangle outer{0.055f, 0.565f, 0.455f, -0.012f};
    const Rectangle front{0.030f, 0.585f, 0.475f, -0.012f};
    const Rectangle middle{-0.26f, 0.585f, 0.475f, -0.012f};
    const Rectangle narrow{-0.36f, 0.42f, 0.36f, -0.04f};
    const Rectangle back{-0.62f, 0.33f, 0.28f, -0.06f};
    builder.addSides(glassEdge, inner, bezel, onHead, true);
    builder.addSides(outer, inner, casing, onHead);
    builder.addSides(front, outer, casing, onHead);
    builder.addSides(middle, front, casing, onHead);
    builder.addSides(narrow, middle, casing, onHead);
    builder.addSides(back, narrow, casing, onHead);
    builder.addFace(back, casing, onHead, true);

    // The glass. Its bulge is only painted.
    const std::array<glm::vec2, 4> ways = {glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f)};
    for (const int i : {0, 1, 2, 0, 2, 3})
    {
        const glm::vec2 way = ways[static_cast<std::size_t>(i)];
        const glm::vec2 place = (2.0f * way - 1.0f) * glm::vec2(screenWidth, screenHeight);
        builder.mesh.vertices.push_back({onHead(glm::vec3(place, 0.0f)), way.y, tilted(glm::vec3(0.0f, 0.0f, 1.0f)), glass + way.x});
    }

    // A keyboard on a sloping shelf.
    builder.addBox({0.47f, 0.155f, 0.030f}, 0.012f, casing, onShelf);
    for (int row = 0; row < 4; ++row)
    {
        const int count = row == 0 ? 1 : 13;
        for (int i = 0; i < count; ++i)
        {
            const glm::vec3 middle = row == 0 ? glm::vec3(0.0f, -0.099f, 0.040f) : middleOfKey(row, i);
            float kind = keys;
            for (std::size_t k = 0; withColouredKeys && k < colouredKeys.size(); ++k)
            {
                kind = colouredKeys[k].row == row && colouredKeys[k].number == i ? coloured + static_cast<float>(k) : kind;
            }
            builder.addBox({row == 0 ? 0.20f : keySize.x, keySize.y, keySize.z}, 0.006f, kind, [&](const glm::vec3& v) { return onShelf(middle + v); });
        }
    }

    // The socket and the plug in it.
    builder.addBox({0.075f, 0.060f, 0.018f}, 0.004f, bezel, [](const glm::vec3& v) { return onHead(socketCenter + v); });
    builder.addBox({0.034f, 0.028f, 0.050f}, 0.004f, rubber, [](const glm::vec3& v) { return onHead(socketCenter + v - glm::vec3(0.0f, 0.0f, 0.055f)); });

    // The post, its foot, and a cable that goes into the ground.
    const auto onGround = [](const glm::vec3& v)
    {
        return v + glm::vec3(0.0f, 0.0f, -0.08f);
    };
    if (withPost)
    {
        builder.addBox({0.085f, 1.05f, 0.07f}, 0.015f, steel, onGround);
        builder.addBox({0.24f, 0.10f, 0.20f}, 0.03f, steel, onGround);
    }
    const std::size_t first = builder.mesh.vertices.size();
    const std::vector<glm::vec3> path = cablePath();
    builder.addTube(path, 0.020f, rubber);

    // How far along the cable it is, from 0 at the plug to 1: see tree.vert.
    const std::size_t corners = (builder.mesh.vertices.size() - first) / (path.size() - 1);
    for (std::size_t i = first; i < builder.mesh.vertices.size(); ++i)
    {
        const bool farther[] = {false, false, true, false, true, true};  // the corners of addQuad()
        const std::size_t piece = (i - first) / corners + (farther[(i - first) % 6] ? 1 : 0);
        builder.mesh.vertices[i].v = static_cast<float>(piece) / static_cast<float>(path.size() - 1);
    }

    return std::move(builder.mesh);
}

MeshData makeCleanTerminal()
{
    return makeCase(false, false);
}

TreeModel makeTerminal()
{
    TreeModel model;
    model.kind = TreeKind::Terminal;
    model.mesh = makeCase(true);
    addWeeds(model.mesh);
    model.crownRadius = 0.01f;  // the sky reaches all of it
    model.nodes = sortForRays(model.mesh);
    return model;
}

TreeModel makeMoldyTerminal()
{
    TreeModel model;
    model.kind = TreeKind::Terminal;
    model.mesh = makeCase(false);
    model.nodes = sortForRays(model.mesh);
    model.crownCenter = glm::vec3(0.0f, 1.40f, -0.05f);
    model.crownRadius = 0.5f;
    model.moldLight = 0.12f;

    // Up the post and the back, over the top, and down along both sides of the screen. What is on
    // top stays a bit back, so that no loose threads hang in front of the letters.
    std::vector<StemPath> stems;
    stems.push_back(stemAlong({{0.0f, 0.0f, -0.08f}, {0.0f, 0.90f, -0.08f}}, 0.10f, 1));
    for (const float side : {-1.0f, 1.0f})
    {
        const int number = side < 0.0f ? 2 : 3;
        const float low = side < 0.0f ? -0.44f : -0.20f;
        stems.push_back(stemAlong({{0.05f * side, 0.85f, -0.12f}, onHead({0.40f * side, -0.40f, -0.38f}), onHead({0.45f * side, 0.30f, -0.36f}),
                                   onHead({0.30f * side, 0.46f, -0.20f}), onHead({0.62f * side, 0.50f, 0.0f}), onHead({0.59f * side, 0.10f, 0.03f}),
                                   onHead({0.585f * side, low, 0.02f})}, 0.022f, number));
    }
    stems.push_back(stemAlong({onHead({-0.57f, 0.470f, -0.06f}), onHead({0.0f, 0.475f, -0.04f}), onHead({0.57f, 0.470f, -0.06f})}, 0.022f, 4));
    stems.push_back(stemAlong({{0.0f, 0.88f, 0.02f}, onShelf({-0.46f, -0.12f, 0.0f}), onShelf({-0.47f, 0.13f, 0.02f})}, 0.018f, 5));

    // Berries where the leaves of the other one are, but not in front of the screen.
    std::mt19937 random(5);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    std::vector<BerryPlace> berries;
    for (int i = 0; i < 34; ++i)
    {
        const float side = between(-1.0f, 1.0f) < 0.0f ? -1.0f : 1.0f;
        const bool onTop = i % 2 == 0;
        const glm::vec3 place = onTop ? glm::vec3(between(-0.57f, 0.57f), 0.465f, between(-0.25f, -0.05f)) : glm::vec3(0.59f * side, between(-0.25f, 0.45f), 0.01f);
        const glm::vec3 out = onTop ? glm::vec3(between(-0.4f, 0.4f), 1.0f, 0.2f) : glm::vec3(side, between(-0.6f, 0.4f), 0.3f);
        berries.push_back({onHead(place), glm::normalize(out), between(0.05f, 0.09f)});
    }
    model.mold = growMoldOn(stems, berries);

    // No glow in the air: these wide threads would show as rays around such tight corners.
    std::erase_if(model.mold.threads, [](const ThreadPoint& point) { return point.glow < 0.0f; });
    return model;
}

// Our eye and where it looks, in the terminal's own frame.
struct Gaze
{
    glm::vec3 eye;
    glm::vec3 ahead;
};

static Gaze gazeAt(const Camera& camera, const Tree& terminal)
{
    // Straight lines stay straight in the terminal's own coordinates, in both spaces.
    const Geometry geometry = camera.geometry();
    const glm::dmat4 place = placeOnFloor(geometry, glm::dvec3(terminal.position));
    const glm::dmat4 fromCamera = inverseMovement(geometry, camera.view() * place);
    const auto toTerminal = [&](const glm::dvec4& point)
    {
        const glm::vec3 v = glm::vec3(glm::dvec3(point) / point.w) * unitsPerRadius(geometry) / terminal.scale;
        const float c = std::cos(terminal.yaw);
        const float s = std::sin(terminal.yaw);
        return glm::vec3(c * v.x - s * v.z, v.y, s * v.x + c * v.z);
    };
    const glm::vec3 eye = toTerminal(fromCamera * glm::dvec4(0.0, 0.0, 0.0, 1.0));
    return {eye, toTerminal(fromCamera * glm::dvec4(0.0, 0.0, -0.1, 1.0)) - eye};
}

static const float reach = terminalReach;

std::optional<glm::vec2> aimAtTerminal(const Camera& camera, const Tree& terminal, float farthest)
{
    const auto [eye, ahead] = gazeAt(camera, terminal);

    const glm::vec3 facing = tilted(glm::vec3(0.0f, 0.0f, 1.0f));
    const float distance = glm::dot(eye - screenCenter, facing);
    const float approach = -glm::dot(ahead, facing);
    if (distance <= 0.0f || approach <= 1e-6f || glm::distance(eye, screenCenter) > farthest)
    {
        return {};
    }
    const glm::vec3 hit = eye + distance / approach * ahead - screenCenter;
    glm::vec2 way(hit.x / screenWidth, glm::dot(hit, tilted(glm::vec3(0.0f, 1.0f, 0.0f))) / screenHeight);
    way *= 1.0f + screenBulge * glm::vec2(way.y * way.y, way.x * way.x);
    return glm::vec2(0.5f + 0.5f * way.x, 0.5f - 0.5f * way.y);
}

bool looksAtTerminal(const Camera& camera, const Tree& terminal)
{
    const std::optional<glm::vec2> aim = aimAtTerminal(camera, terminal, 9.0f);
    return aim && aim->x > -0.25f && aim->x < 1.25f && aim->y > -0.25f && aim->y < 1.8f;
}

std::optional<int> aimsAtKey(const Camera& camera, const Tree& terminal)
{
    const auto [eye, ahead] = gazeAt(camera, terminal);
    const glm::vec3 middle = onShelf(glm::vec3(0.0f, 0.0f, 0.040f + keySize.z));
    const glm::vec3 up = onShelf(glm::vec3(0.0f, 1.0f, 0.0f)) - shelfCenter;
    const glm::vec3 out = onShelf(glm::vec3(0.0f, 0.0f, 1.0f)) - shelfCenter;
    const float distance = glm::dot(eye - middle, out);
    const float approach = -glm::dot(ahead, out);
    if (distance <= 0.0f || approach <= 1e-6f || glm::distance(eye, middle) > reach)
    {
        return {};
    }
    const glm::vec3 hit = eye + distance / approach * ahead - middle;
    const glm::vec2 place(hit.x, glm::dot(hit, up));

    // Nothing shows where exactly we look, so the nearest one counts, even from some way off.
    std::optional<int> nearest;
    float shortest = 0.14f;
    for (std::size_t k = 0; k < colouredKeys.size(); ++k)
    {
        const float away = glm::distance(place, glm::vec2(middleOfKey(colouredKeys[k].row, colouredKeys[k].number)));
        if (away < shortest)
        {
            shortest = away;
            nearest = static_cast<int>(k);
        }
    }
    return nearest;
}

bool aimsAtCable(const Camera& camera, const Tree& terminal)
{
    const auto [eye, ahead] = gazeAt(camera, terminal);
    if (eye.z > -0.3f)
    {
        return false;  // the computer is in the way
    }
    const glm::vec3 direction = glm::normalize(ahead);
    for (const glm::vec3& point : cablePath())
    {
        const float along = glm::dot(point - eye, direction);
        if (along > 0.0f && along < reach && glm::distance(eye + along * direction, point) < 0.16f)
        {
            return true;
        }
    }
    return false;
}

// The other way around than in gazeAt(): from the terminal's own frame into the world.
static glm::dvec4 inWorld(Geometry geometry, const Tree& terminal, const glm::vec3& v)
{
    const float c = std::cos(terminal.yaw);
    const float s = std::sin(terminal.yaw);
    const glm::dvec3 turned = glm::dvec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z) * static_cast<double>(terminal.scale / unitsPerRadius(geometry));
    const double size = geometry == Geometry::Hyperbolic ? std::sqrt(1.0 - glm::dot(turned, turned)) : 1.0;
    return placeOnFloor(geometry, glm::dvec3(terminal.position)) * glm::dvec4(turned, 1.0) / size;
}

CableView beforeCable(const Camera& camera, const Tree& terminal, float distance, const glm::vec3& beside)
{
    const Geometry geometry = camera.geometry();
    // Right behind it, but not farther to the side than necessary.
    const glm::vec3 plug = onHead(socketCenter - glm::vec3(0.0f, 0.0f, 0.09f));
    const glm::vec3 away = gazeAt(camera, terminal).eye - plug;
    const float angle = std::clamp(std::atan2(away.x, -away.z), -0.45f, 0.45f);
    const glm::vec3 stand(plug.x + distance * std::sin(angle), 0.0f, plug.z - distance * std::cos(angle));
    return {offsetOf(geometry, inWorld(geometry, terminal, stand)), offsetOf(geometry, camera.view() * inWorld(geometry, terminal, plug + beside))};
}

ScreenView beforeScreen(Geometry geometry, const Tree& terminal, double share, double aspect)
{
    const double distance = std::max(static_cast<double>(screenWidth) / aspect, static_cast<double>(screenHeight)) / (share * static_cast<double>(tanHalfView));
    const glm::dvec4 eye = inWorld(geometry, terminal, onHead({0.0f, 0.0f, static_cast<float>(distance)}));

    // Down to the floor, the reverse of placeOnFloor().
    glm::dvec4 below(eye.x, 0.0, eye.z, eye.w);
    double height = eye.y;
    if (geometry == Geometry::Hyperbolic)
    {
        below /= std::sqrt(below.w * below.w - below.x * below.x - below.z * below.z);
        height = std::asinh(eye.y) * static_cast<double>(unitsPerRadius(geometry));
    }
    return {offsetOf(geometry, below), height, inWorld(geometry, terminal, screenCenter)};
}

std::array<glm::vec2, 4> screenCorners(const Camera& camera, const Tree& terminal, double aspect)
{
    const glm::vec2 ways[] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    std::array<glm::vec2, 4> corners{};
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const glm::vec3 corner = onHead({ways[i].x * screenWidth, ways[i].y * screenHeight, 0.0f});
        const glm::dvec4 seen = camera.view() * inWorld(camera.geometry(), terminal, corner);
        corners[i] = glm::vec2(glm::dvec2(seen.x / aspect, seen.y) / (-seen.z * static_cast<double>(tanHalfView)));
    }
    return corners;
}

} // namespace engine
