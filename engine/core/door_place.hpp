#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/gl.hpp"

#include <glm/glm.hpp>

#include <optional>

namespace engine
{

// A door in the wall of a room in flat space. Two rooms that share a door each have one of these, and do not need to know where
// the other room is. Places are along x and z, in units.
struct DoorPlace
{
    glm::dvec2 middle{0.0};  // on the floor, in the plane of the wall
    glm::dvec2 out{0.0, 1.0};  // of the room, with length 1
};

// The same camera, as the room on the other side of the door sees it. So the view does not change when we go through.
Camera throughDoor(const Camera& camera, const DoorPlace& here, const DoorPlace& there);

// A part of the picture, in pixels from the lower left.
struct PictureArea
{
    glm::ivec2 corner{0};
    glm::ivec2 size{0};
};

// Where the gap between the leaves is in the picture, or nothing if it is out of sight. "open" is from 0 to 1.
std::optional<PictureArea> gapInPicture(const Camera& camera, const DoorPlace& door, float open, int width, int height);

// As long as this lives, nothing outside of the area is drawn or cleared.
class OnlyInArea
{
public:
    explicit OnlyInArea(const PictureArea& area);
    ~OnlyInArea();
    OnlyInArea(const OnlyInArea&) = delete;
    OnlyInArea& operator=(const OnlyInArea&) = delete;
};

} // namespace engine
