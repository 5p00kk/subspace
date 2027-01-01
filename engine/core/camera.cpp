#include "engine/core/camera.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

// How far we may go from the origin along the floor, and above or below it, in units.
static const double worldRadius = 30.0;
static const double maxHeight = 20.0;

static glm::dmat4 rotation(double angle, const glm::dvec3& axis)
{
    return glm::rotate(glm::dmat4(1.0), angle, axis);
}

Camera::Camera(Geometry geometry, const glm::dvec3& start, double pitch)
    : space(geometry),
      body(translation(geometry, glm::dvec3(start.x, 0.0, start.z))),
      height(start.y),
      headPitch(pitch)
{
}

void Camera::move(const glm::dvec3& localStep)
{
    height = std::clamp(height + localStep.y, -maxHeight, maxHeight);

    // Multiplying on the right applies the step in our frame, not the world's.
    const glm::dvec3 floorStep(localStep.x, 0.0, localStep.z);
    const glm::dmat4 moved = straighten(space, body * translation(space, floorStep));

    // Refuse steps that leave the world, but always allow coming back.
    const double before = glm::length(offsetOf(space, body[3]));
    const double after = glm::length(offsetOf(space, moved[3]));
    if (after <= worldRadius || after < before)
    {
        body = moved;
    }
}

void Camera::stayWithin(double reach)
{
    const glm::dvec3 offset = floorOffset();
    const double away = glm::length(offset);
    if (away > reach)
    {
        // In the world's frame, straight towards the origin.
        body = translation(space, offset * (reach - away) / away) * body;
    }
}

void Camera::setFloorPlace(double x, double z)
{
    const glm::dvec3 offset = floorOffset();
    body = translation(space, glm::dvec3(x, 0.0, z)) * translation(space, glm::dvec3(-offset.x, 0.0, -offset.z)) * body;
}

void Camera::stayOutside(const glm::dvec2& middle, double reach)
{
    const glm::dvec3 offset = floorOffset();
    const glm::dvec2 way = glm::dvec2(offset.x, offset.z) - middle;
    const double away = std::max(glm::length(way), 1e-6);
    if (away < reach)
    {
        const glm::dvec2 step = way * ((reach - away) / away);
        body = translation(space, glm::dvec3(step.x, 0.0, step.y)) * body;
    }
}

double Camera::beyondWall(const glm::dvec2& way, double distance) const
{
    const double along = way.x * body[3].x + way.y * body[3].z;
    if (space == Geometry::Flat)
    {
        return along - distance;
    }
    const double d = distance * radiiPerUnit();
    return std::asinh(along * std::cosh(d) - body[3].w * std::sinh(d)) / radiiPerUnit();
}

void Camera::goToWall(const glm::dvec2& way, double distance)
{
    const double beyond = beyondWall(way, distance);
    glm::dvec4 goal = body[3];
    if (space == Geometry::Flat)
    {
        goal -= beyond * glm::dvec4(way.x, 0.0, way.y, 0.0);
    }
    else
    {
        // The foot of the line that meets the wall at a right angle.
        const double d = distance * radiiPerUnit();
        const double away = beyond * radiiPerUnit();
        const glm::dvec4 normal(way.x * std::cosh(d), 0.0, way.y * std::cosh(d), std::sinh(d));
        goal = (goal - std::sinh(away) * normal) / std::cosh(away);
    }

    // As a step in our own frame, because then we do not turn on the way.
    const glm::dvec3 step = offsetOf(space, inverseMovement(space, body) * goal);
    body = straighten(space, body * translation(space, glm::dvec3(step.x, 0.0, step.z)));
}

void Camera::turn(double yaw, double pitch)
{
    body = straighten(space, body * rotation(yaw, glm::dvec3(0.0, 1.0, 0.0)));

    // Stop just short of straight up or down.
    const double limit = glm::radians(89.0);
    headPitch = std::clamp(headPitch + pitch, -limit, limit);
}

void Camera::setGeometry(Geometry newGeometry)
{
    // Split the body into "slide from the origin" and "turn", then redo the slide.
    const glm::dvec3 offset = offsetOf(space, body[3]);
    const glm::dmat4 facing = translation(space, -offset) * body;
    body = straighten(newGeometry, translation(newGeometry, offset) * facing);
    space = newGeometry;
}

Geometry Camera::geometry() const
{
    return space;
}

double Camera::eyeHeight() const
{
    return height;
}

void Camera::setEyeHeight(double newHeight)
{
    height = std::clamp(newHeight, -maxHeight, maxHeight);
}

glm::dvec3 Camera::floorOffset() const
{
    return offsetOf(space, body[3]);
}

bool Camera::looksAt(const glm::dvec4& point, double size, double reach) const
{
    const glm::dvec3 way = offsetOf(space, view() * point);
    const double distance = glm::length(way);
    return way.z < 0.0 && distance < reach && glm::length(glm::dvec2(way)) < size;
}

glm::dmat4 Camera::view() const
{
    const glm::dmat4 eye = body * translation(space, glm::dvec3(0.0, height, 0.0)) *
                           rotation(headPitch, glm::dvec3(1.0, 0.0, 0.0));
    return inverseMovement(space, eye);
}

glm::dmat3 Camera::turning() const
{
    return glm::dmat3(translation(space, -offsetOf(space, body[3])) * body * rotation(headPitch, glm::dvec3(1.0, 0.0, 0.0)));
}

glm::dmat4 Camera::bentView(double bend) const
{
    // A smaller world is the same as a weaker curvature.
    const Geometry curved = Geometry::Hyperbolic;
    const glm::dvec3 offset = offsetOf(space, body[3]);
    const glm::dmat4 facing = translation(space, -offset) * body;
    const glm::dmat4 eye = translation(curved, bend * offset) * facing * translation(curved, glm::dvec3(0.0, bend * height, 0.0)) *
                           rotation(headPitch, glm::dvec3(1.0, 0.0, 0.0));
    return inverseMovement(curved, eye);
}

} // namespace engine
