#include "engine/core/door_place.hpp"

#include "engine/core/view.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace engine
{

// These must match sliding_door.glsl.
static const double doorHalf = 1.15;
static const double doorHeight = 2.90;
static const double mostDepth = 0.16;

static glm::dvec2 rightOf(const glm::dvec2& way)
{
    return {-way.y, way.x};
}

// How far we have turned to the left when we look that way.
static double yawOf(const glm::dvec2& way)
{
    return std::atan2(-way.x, -way.y);
}

Camera throughDoor(const Camera& camera, const DoorPlace& here, const DoorPlace& there)
{
    const glm::dvec3 offset = camera.floorOffset();
    const glm::dvec2 away = glm::dvec2(offset.x, offset.z) - here.middle;
    const glm::dvec2 into = -there.out;
    const glm::dvec2 place = there.middle + glm::dot(away, here.out) * into + glm::dot(away, rightOf(here.out)) * rightOf(into);
    Camera moved = camera;
    moved.turn(yawOf(into) - yawOf(here.out), 0.0);
    moved.setFloorPlace(place.x, place.y);
    return moved;
}

std::optional<PictureArea> gapInPicture(const Camera& camera, const DoorPlace& door, float open, int width, int height)
{
    if (open <= 0.0f)
    {
        return std::nullopt;
    }
    const glm::dmat4 view = camera.view();
    const glm::dvec3 offset = camera.floorOffset();
    const double distance = glm::dot(door.middle - glm::dvec2(offset.x, offset.z), door.out);
    if (distance < 0.05)
    {
        return PictureArea{{0, 0}, {width, height}};  // we stand in the door, and the gap is all around us
    }
    const double doorDepth = mostDepth * glm::smoothstep(0.0, 1.2, distance);
    const auto cornerAt = [&](double along, double up, double deep)
    {
        const glm::dvec2 place = door.middle + along * rightOf(door.out) + deep * door.out;
        return glm::dvec3(view * glm::dvec4(place.x, up, place.y, 1.0));
    };

    // All that we see of the other room is between the leaves, or on the floor before them. Some doors are only painted on the wall,
    // so there the leaves have no depth.
    const double gap = doorHalf * static_cast<double>(open);
    const std::array<std::array<glm::dvec3, 4>, 3> shapes{{
        {cornerAt(-gap, 0.0, doorDepth), cornerAt(gap, 0.0, doorDepth), cornerAt(gap, doorHeight, doorDepth), cornerAt(-gap, doorHeight, doorDepth)},
        {cornerAt(-gap, 0.0, 0.0), cornerAt(gap, 0.0, 0.0), cornerAt(gap, doorHeight, 0.0), cornerAt(-gap, doorHeight, 0.0)},
        {cornerAt(-doorHalf, 0.0, 0.0), cornerAt(doorHalf, 0.0, 0.0), cornerAt(doorHalf, 0.0, doorDepth), cornerAt(-doorHalf, 0.0, doorDepth)},
    }};
    const glm::dvec2 half = static_cast<double>(tanHalfView) * glm::dvec2(static_cast<double>(width) / height, 1.0);
    const double nearest = 1e-3;
    glm::dvec2 low(1.0);
    glm::dvec2 high(-1.0);
    const auto include = [&](const glm::dvec3& corner)
    {
        const glm::dvec2 place = glm::clamp(glm::dvec2(corner) / (-corner.z * half), -1.0, 1.0);
        low = glm::min(low, place);
        high = glm::max(high, place);
    };
    for (const auto& shape : shapes)
    {
        for (std::size_t i = 0; i < shape.size(); ++i)
        {
            const glm::dvec3& from = shape[i];
            const glm::dvec3& to = shape[(i + 1) % shape.size()];
            if (from.z < -nearest)
            {
                include(from);
            }
            if ((from.z < -nearest) != (to.z < -nearest))
            {
                include(glm::mix(from, to, (-nearest - from.z) / (to.z - from.z)));  // leave out what is behind us
            }
        }
    }
    if (low.x >= high.x || low.y >= high.y)
    {
        return std::nullopt;
    }

    // A little more, for smooth edges.
    const glm::dvec2 size(width, height);
    const glm::ivec2 first = glm::max(glm::ivec2(glm::floor((0.5 + 0.5 * low) * size)) - 2, glm::ivec2(0));
    const glm::ivec2 last = glm::min(glm::ivec2(glm::ceil((0.5 + 0.5 * high) * size)) + 2, glm::ivec2(width, height));
    return PictureArea{first, last - first};
}

OnlyInArea::OnlyInArea(const PictureArea& area)
{
    glScissor(area.corner.x, area.corner.y, area.size.x, area.size.y);
    glEnable(GL_SCISSOR_TEST);
}

OnlyInArea::~OnlyInArea()
{
    glDisable(GL_SCISSOR_TEST);
}

} // namespace engine
