#include "engine/core/free_camera.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

static glm::dmat3 orthonormalize(const glm::dmat3& m)
{
    const glm::dvec3 x = glm::normalize(m[0]);
    const glm::dvec3 z = glm::normalize(glm::cross(x, m[1]));
    return glm::dmat3(x, glm::cross(z, x), z);
}

// How the components of a carried vector change while turning with angular velocity
// "w", so that it stays parallel to itself (the Levi-Civita connection).
static glm::dvec3 carry(const glm::dvec3& w, const glm::dvec3& vector, const glm::dvec3& moments)
{
    return -0.5 * (moments * glm::cross(w, vector) - glm::cross(moments * w, vector) +
                   glm::cross(w, moments * vector)) / moments;
}

static glm::dquat turnRate(const glm::dquat& place, const glm::dvec3& w)
{
    return place * glm::dquat(0.0, w) * 0.5;
}

FreeCamera::FreeCamera(const glm::dvec3& moments)
    : position(glm::normalize(glm::dquat(1.0, 0.42, 0.34, 0.80))),
      nearestCube(1.0, 0.0, 0.0, 0.0)
{
    // Look towards the big cube at the quaternion 1.
    const glm::dvec3 toCube = -glm::dvec3(position.x, position.y, position.z) * glm::sqrt(moments);
    const glm::dvec3 back = -glm::normalize(toCube);
    const glm::dvec3 right = glm::normalize(glm::cross(glm::dvec3(0.0, 1.0, 0.0), back));
    orientation = glm::dmat3(right, glm::cross(back, right), back);
}

void FreeCamera::move(const glm::dvec3& localStep, const glm::dvec3& moments)
{
    const double distance = glm::length(localStep);
    if (distance == 0.0)
    {
        return;
    }
    if (flat)
    {
        moveFlat(localStep, moments);
        return;
    }

    // Switch from unit vectors to angular velocities.
    const glm::dvec3 scale = glm::sqrt(moments);
    glm::dmat3 carried;
    for (int i = 0; i < 3; ++i)
    {
        carried[i] = orientation[i] / scale;
    }

    // Many tiny midpoint steps. Our heading is fixed relative to our own axes, so
    // carrying the axes along keeps us on a straight line.
    const int count = static_cast<int>(std::ceil(distance / 0.005));
    const glm::dvec3 step = localStep / static_cast<double>(count);
    for (int n = 0; n < count; ++n)
    {
        const glm::dvec3 w = carried * step;
        glm::dmat3 halfway;
        for (int i = 0; i < 3; ++i)
        {
            halfway[i] = carried[i] + 0.5 * carry(w, carried[i], moments);
        }
        const glm::dvec3 middleW = halfway * step;
        const glm::dquat middle = position + turnRate(position, w) * 0.5;

        position = glm::normalize(position + turnRate(middle, middleW));
        for (int i = 0; i < 3; ++i)
        {
            carried[i] += carry(middleW, halfway[i], moments);
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        orientation[i] = carried[i] * scale;
    }
    orientation = orthonormalize(orientation);
}

void FreeCamera::turn(double yaw, double pitch, double roll)
{
    glm::dmat4 rotation(1.0);
    rotation = glm::rotate(rotation, yaw, glm::dvec3(0.0, 1.0, 0.0));
    rotation = glm::rotate(rotation, pitch, glm::dvec3(1.0, 0.0, 0.0));
    rotation = glm::rotate(rotation, roll, glm::dvec3(0.0, 0.0, 1.0));
    orientation = orthonormalize(orientation * glm::dmat3(rotation));
}

// The orientation reached by turning steadily from "start".
static glm::dquat turnBy(const glm::dquat& start, const glm::dvec3& turn)
{
    const double angle = glm::length(turn);
    return angle == 0.0 ? start : start * glm::angleAxis(angle, turn / angle);
}

void FreeCamera::moveFlat(const glm::dvec3& localStep, const glm::dvec3& moments)
{
    offset += orientation * localStep / glm::sqrt(moments);

    // The grid repeats after half a turn, so stay close to the nearest cube.
    for (int axis = 0; axis < 3; ++axis)
    {
        glm::dvec3 halfTurn(0.0);
        halfTurn[axis] = glm::pi<double>() * std::round(offset[axis] / glm::pi<double>());
        nearestCube = turnBy(nearestCube, halfTurn);
        offset -= halfTurn;
    }
}

void FreeCamera::setFlat(bool newFlat)
{
    if (newFlat == flat)
    {
        return;
    }
    flat = newFlat;
    if (!flat)
    {
        position = glm::normalize(turnBy(nearestCube, offset));
        return;
    }

    // The big cubes are where one coordinate is 1 or -1 and the others are 0.
    int largest = 0;
    for (int i = 1; i < 4; ++i)
    {
        if (std::abs(position[i]) > std::abs(position[largest]))
        {
            largest = i;
        }
    }
    nearestCube = glm::dquat(0.0, 0.0, 0.0, 0.0);
    nearestCube[largest] = position[largest] > 0.0 ? 1.0 : -1.0;

    const glm::dquat fromCube = glm::conjugate(nearestCube) * position;
    const glm::dvec3 axis(fromCube.x, fromCube.y, fromCube.z);
    const double length = glm::length(axis);
    offset = length == 0.0 ? glm::dvec3(0.0) : axis / length * 2.0 * std::atan2(length, fromCube.w);
}

glm::dquat FreeCamera::place() const
{
    return flat ? turnBy(nearestCube, offset) : position;
}

const glm::dvec3& FreeCamera::flatOffset() const
{
    return offset;
}

const glm::dmat3& FreeCamera::axes() const
{
    return orientation;
}

} // namespace engine
