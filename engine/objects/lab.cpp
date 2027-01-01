#include "engine/objects/lab.hpp"

#include "engine/core/geometry.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace engine
{

// These must match curved_lab.glsl and lab_size.glsl.
static const int wallCount = 10;
static const float roomHeight = 6.6f;    // units
static const float planterWidth = 1.62f;  // half of it, with its rim
enum Part
{
    Floor,
    Wall,
    Ceiling,
    Planter
};

std::vector<Vertex> makeCurvedLab()
{
    std::vector<Vertex> vertices;
    const float unit = 1.0f / unitsPerRadius(Geometry::Hyperbolic);

    // Coordinates in which straight lines are straight: the point divided by its w.
    const auto addTriangle = [&](const std::array<glm::vec3, 3>& corners, Part part, int number)
    {
        for (const glm::vec3& corner : corners)
        {
            vertices.push_back({glm::vec4(corner, 1.0f), glm::vec3(part, number, 0.0f)});
        }
    };

    // Seen from inside, corners go counterclockwise.
    const auto addQuad = [&](const std::array<glm::vec3, 4>& c, Part part, int number)
    {
        addTriangle({c[0], c[1], c[2]}, part, number);
        addTriangle({c[0], c[2], c[3]}, part, number);
    };

    const float half = glm::pi<float>() / static_cast<float>(wallCount);
    const float toWall = std::tanh(std::acosh(std::cos(glm::quarter_pi<float>()) / std::sin(half)));
    const float toCorner = toWall / std::cos(half);
    const float top = std::tanh(roomHeight * unit);
    const auto atCeiling = [top](const glm::vec3& foot)
    {
        return foot + glm::vec3(0.0f, top * std::sqrt(1.0f - glm::dot(foot, foot)), 0.0f);
    };
    const int columns = 10;  // of each wall
    const int rings = 10;    // of the ceiling
    for (int wall = 0; wall < wallCount; ++wall)
    {
        const auto cornerAt = [&](float side)
        {
            const float angle = 2.0f * half * static_cast<float>(wall) + side * half;
            return toCorner * glm::vec3(std::sin(angle), 0.0f, -std::cos(angle));
        };
        const glm::vec3 left = cornerAt(-1.0f);
        const glm::vec3 right = cornerAt(1.0f);
        const glm::vec3 middle(0.0f);
        addTriangle({middle, right, left}, Floor, 0);
        for (int i = 0; i < columns; ++i)
        {
            const glm::vec3 a = glm::mix(left, right, static_cast<float>(i) / columns);
            const glm::vec3 b = glm::mix(left, right, static_cast<float>(i + 1) / columns);
            addQuad({a, b, atCeiling(b), atCeiling(a)}, Wall, wall);
            for (int ring = 0; ring < rings; ++ring)
            {
                const float in = static_cast<float>(ring) / rings;
                const float out = static_cast<float>(ring + 1) / rings;
                addQuad({atCeiling(in * a), atCeiling(out * a), atCeiling(out * b), atCeiling(in * b)}, Ceiling, 0);
            }
        }
    }

    // The planter, seen from outside.
    const float w = std::tanh(planterWidth * unit);
    const float h = std::tanh(labPlanterTop * unit);
    addQuad({glm::vec3(w, 0.0f, w), glm::vec3(w, 0.0f, -w), glm::vec3(w, h, -w), glm::vec3(w, h, w)}, Planter, 0);
    addQuad({glm::vec3(-w, 0.0f, -w), glm::vec3(-w, 0.0f, w), glm::vec3(-w, h, w), glm::vec3(-w, h, -w)}, Planter, 1);
    addQuad({glm::vec3(-w, 0.0f, w), glm::vec3(w, 0.0f, w), glm::vec3(w, h, w), glm::vec3(-w, h, w)}, Planter, 2);
    addQuad({glm::vec3(w, 0.0f, -w), glm::vec3(-w, 0.0f, -w), glm::vec3(-w, h, -w), glm::vec3(w, h, -w)}, Planter, 3);
    addQuad({glm::vec3(-w, h, w), glm::vec3(w, h, w), glm::vec3(w, h, -w), glm::vec3(-w, h, -w)}, Planter, 4);
    return vertices;
}

float labDoorDistance(Geometry geometry)
{
    const double toWall = std::acosh(std::cos(glm::quarter_pi<double>()) / std::sin(glm::pi<double>() / wallCount));
    return geometry == Geometry::Hyperbolic ? static_cast<float>(toWall / radiiPerUnit()) : 8.0f;  // must match lab_size.glsl
}

void stayInLab(Camera& camera, float doorOpen)
{
    const double margin = 0.5;  // the curtain opens closer to us than that, see CinemaVisit
    if (const glm::dvec3 place = camera.floorOffset(); doorOpen > 0.0f && camera.geometry() == Geometry::Flat)
    {
        const double wall = -static_cast<double>(labDoorDistance(Geometry::Flat));
        const double room = 1.15 * static_cast<double>(doorOpen) - 0.3;  // the door is in lab.glsl
        const bool between = place.z < wall + margin - 0.15 && std::abs(place.x) < 1.15;  // the leaves
        if (room > 0.0 && place.z < wall + margin && (between || std::abs(place.x) < room))
        {
            camera.setFloorPlace(std::clamp(place.x, -room, room), std::max(place.z, wall - 0.6));
            return;
        }
    }
    const bool curved = camera.geometry() == Geometry::Hyperbolic;
    const int count = curved ? wallCount : 4;

    // Far outside, going back to one wall can lead beyond another.
    for (int round = 0; round < 4; ++round)
    {
        for (int i = 0; i < count; ++i)
        {
            const double angle = glm::two_pi<double>() * i / count;
            const glm::dvec2 way(std::sin(angle), -std::cos(angle));
            const double toWall = curved || i % 2 == 0 ? static_cast<double>(labDoorDistance(camera.geometry())) : 9.0;  // must match lab_size.glsl
            if (camera.beyondWall(way, toWall - margin) > 0.0)
            {
                camera.goToWall(way, toWall - margin);
            }
        }
    }

    // The planter lets us out through its nearest side.
    const double size = static_cast<double>(planterWidth) + 0.35;
    glm::dvec2 nearest(0.0);
    double least = -1e9;
    for (const glm::dvec2& way : {glm::dvec2(1.0, 0.0), glm::dvec2(-1.0, 0.0), glm::dvec2(0.0, 1.0), glm::dvec2(0.0, -1.0)})
    {
        if (const double beyond = camera.beyondWall(way, size); beyond > least)
        {
            least = beyond;
            nearest = way;
        }
    }
    if (least < 0.0)
    {
        camera.goToWall(nearest, size);
    }
}

bool isNearLabDoor(const Camera& camera)
{
    const glm::dvec3 place = camera.floorOffset();
    return camera.geometry() == Geometry::Flat && glm::length(glm::dvec2(place.x, place.z + 8.0)) < 2.6;
}

bool isThroughLabDoor(const Camera& camera)
{
    return camera.geometry() == Geometry::Flat && camera.floorOffset().z < -8.05;
}

Camera enteringLab()
{
    Camera camera(Geometry::Flat, glm::dvec3(0.0, 0.0, -7.2), 0.0);
    camera.turn(glm::pi<double>(), 0.0);
    return camera;
}

static const double switchReach = 3.5;  // units

bool aimsAtSwitch(const Camera& camera)
{
    // Must match lab.glsl. The door is in the wall straight ahead of where we start.
    const double aside = 2.0;
    const double height = 1.35;
    glm::dvec4 place(aside, height, -8.0, 1.0);
    if (camera.geometry() == Geometry::Hyperbolic)
    {
        const double unit = radiiPerUnit();
        const double toWall = std::acosh(std::cos(glm::quarter_pi<double>()) / std::sin(glm::pi<double>() / wallCount));
        const glm::dvec4 wall(0.0, 0.0, -std::sinh(toWall), std::cosh(toWall));
        const glm::dvec4 foot = std::cosh(aside * unit) * wall + glm::dvec4(std::sinh(aside * unit), 0.0, 0.0, 0.0);
        place = std::cosh(height * unit) * foot + glm::dvec4(0.0, std::sinh(height * unit), 0.0, 0.0);
    }
    return camera.looksAt(place, 0.22, switchReach);
}

static const float cordEnd = 1.35f;  // units above the floor

TreeModel makeCord()
{
    TreeModel model;
    model.crownCenter = glm::vec3(0.0f, cordEnd - 1.2f, 0.0f);  // all of it is outside, where mold is brightest
    model.crownRadius = 1.2f;
    model.moldLight = 0.05f;
    model.kind = TreeKind::Cord;

    StemPath path;
    path.stem = 300;
    path.levels = 7;
    path.parentDirection = glm::vec3(0.0f);
    const float top = 9.0f;
    const int pieces = 60;
    for (int i = 0; i <= pieces; ++i)
    {
        StemPoint point;
        point.along = (top - cordEnd) * static_cast<float>(i) / static_cast<float>(pieces);
        point.center = glm::vec3(0.012f * std::sin(2.1f * point.along), cordEnd + point.along, 0.012f * std::cos(1.7f * point.along));
        point.radius = 0.014f;
        path.points.push_back(point);
    }
    weaveMold({path}, 0.4f, model.mold);

    // Something to hold on to.
    model.mold.berries.push_back({{0.0f, cordEnd - 0.03f, 0.0f}, 0.050f, 0.55f});
    for (int i = 0; i < 5; ++i)
    {
        const float turn = glm::two_pi<float>() * static_cast<float>(i) / 5.0f;
        model.mold.berries.push_back({{0.040f * std::cos(turn), cordEnd + 0.025f, 0.040f * std::sin(turn)}, 0.022f, 0.2f + 0.13f * static_cast<float>(i)});
    }

    // Everything that searches trees with rays needs a triangle. This one is under the ground.
    for (const glm::vec3& corner : {glm::vec3(0.0f, -0.5f, 0.0f), glm::vec3(0.001f, -0.499f, 0.0f), glm::vec3(0.0f, -0.5f, 0.001f)})
    {
        model.mesh.vertices.push_back({corner, 0.0f, glm::vec3(0.0f, 1.0f, 0.0f), 10.0f});
    }
    model.nodes = sortForRays(model.mesh);
    return model;
}

bool aimsAtCord(const Camera& camera, const Tree& cord)
{
    // Anywhere on the part that we could reach.
    for (float above = -0.1f; above < 0.9f; above += 0.1f)
    {
        const glm::dvec3 place(cord.position + glm::vec3(0.0f, cordEnd + above, 0.0f));
        if (camera.looksAt(pointAt(camera.geometry(), place), 0.22, switchReach))
        {
            return true;
        }
    }
    return false;
}

} // namespace engine
