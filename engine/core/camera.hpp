#pragma once

#include "engine/core/geometry.hpp"

#include <glm/glm.hpp>

namespace engine
{

// A first-person camera stored as a transform instead of position + angles.
// Every move is a small step in the camera's own frame, multiplied onto "body".
class Camera
{
public:
    Camera(Geometry geometry, const glm::dvec3& start, double pitch);

    // Step along our own axes, in units: +x right, +y up, -z forward.
    void move(const glm::dvec3& localStep);

    // Goes back to at most this far from the origin along the floor, in units.
    void stayWithin(double reach);

    // Or this far away from a place on the floor, at a distance along x and z from the origin.
    void stayOutside(const glm::dvec2& middle, double reach);

    // How far we are beyond a straight, upright wall, in units, or less than 0 before it. The wall is at
    // a right angle to "way", a direction along x and z of length 1, and this far from the origin.
    double beyondWall(const glm::dvec2& way, double distance) const;

    // Goes straight back to it, or straight on to it if we were before it. The view does not turn.
    void goToWall(const glm::dvec2& way, double distance);

    // Moves us somewhere else on the floor, in units. The view stays as it is.
    void setFloorPlace(double x, double z);

    // Radians. Positive yaw turns left, positive pitch looks up.
    void turn(double yaw, double pitch);

    // Switch space, keeping our distance and direction from the origin.
    void setGeometry(Geometry newGeometry);

    Geometry geometry() const;

    // How far the eye is above the flat floor, in units.
    double eyeHeight() const;
    void setEyeHeight(double newHeight);

    // Distance and direction from the origin along the floor, in units.
    glm::dvec3 floorOffset() const;

    // Whether the middle of our view is on something this big around "point", within "reach".
    // Both in units.
    bool looksAt(const glm::dvec4& point, double size, double reach) const;

    // Which way we look, whatever the space: turns directions of the camera into those at the origin.
    glm::dmat3 turning() const;

    // world -> camera
    glm::dmat4 view() const;

    // The same as if our flat space was curved this much already, from 0 to 1 for hyperbolic space or
    // even beyond. Lengths there are in curvature radii.
    glm::dmat4 bentView(double bend) const;

private:
    // The body stays on the floor; height and pitch are added on top. In curved
    // space, flying straight ahead would carry us away from the floor and tilt it.
    Geometry space;
    glm::dmat4 body;
    double height;
    double headPitch;
};

} // namespace engine
