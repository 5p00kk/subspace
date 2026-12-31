#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace engine
{

// The camera for tumbling space: it floats freely, since there is no floor.
//
// A place is an orientation (a unit quaternion), and the space's distances come
// from three moments of inertia. See shaders/tumble.frag.
class FreeCamera
{
public:
    explicit FreeCamera(const glm::dvec3& moments);

    // Step along our own axes: +x right, +y up, -z forward. We follow a straight
    // line of this space and arrive without having been twisted.
    void move(const glm::dvec3& localStep, const glm::dvec3& moments);

    // Radians. Positive yaw turns left, pitch looks up, roll tilts left.
    void turn(double yaw, double pitch, double roll);

    // Switch to the flat copy of the scene and back, staying at the same spot
    // relative to the nearest big cube.
    void setFlat(bool newFlat);

    glm::dquat place() const;

    // Where we are in the flat copy, measured from the nearest big cube.
    const glm::dvec3& flatOffset() const;

    // Our right, up and backward axes, as unit vectors measured along the body axes.
    const glm::dmat3& axes() const;

private:
    void moveFlat(const glm::dvec3& localStep, const glm::dvec3& moments);

    bool flat = false;
    glm::dquat position;     // curved space only
    glm::dquat nearestCube;  // flat copy only
    glm::dvec3 offset{0.0};  // flat copy only
    glm::dmat3 orientation;
};

} // namespace engine
