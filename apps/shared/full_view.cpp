#include "shared/full_view.hpp"

#include "engine/core/view.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

using namespace engine;

static const double timeToEnter = 0.9;  // seconds

FullView::Pose FullView::poseOf(const Camera& camera)
{
    const glm::dmat4 fromCamera = glm::inverse(camera.view());
    const glm::dvec3 ahead = -glm::dvec3(fromCamera[2]);
    return {glm::dvec3(fromCamera[3]), std::atan2(-ahead.x, -ahead.z), std::asin(std::clamp(ahead.y, -1.0, 1.0))};
}

bool FullView::looksAt(const Camera& camera, const FlatScreen& goal)
{
    const glm::dmat4 fromCamera = glm::inverse(camera.view());
    const glm::dvec3 eye(fromCamera[3]);
    const glm::dvec3 ahead = -glm::dvec3(fromCamera[2]);
    if (ahead.z > -1e-3)
    {
        return false;
    }
    const glm::dvec2 hit(eye + ahead * ((goal.middle.z - eye.z) / ahead.z) - goal.middle);
    return std::abs(hit.x) < goal.half.x && std::abs(hit.y) < goal.half.y;
}

void FullView::enter(const Camera& camera, const FlatScreen& goal)
{
    if (!isFree())
    {
        inside = true;  // even if we were on the way back
        return;
    }
    if (looksAt(camera, goal))
    {
        screen = goal;
        before = poseOf(camera);
        inside = true;
    }
}

void FullView::leave()
{
    inside = false;
}

void FullView::update(Camera& camera, double aspect, double seconds)
{
    if (isFree())
    {
        return;
    }
    part = std::clamp(part + (inside ? seconds : -seconds) / timeToEnter, 0.0, 1.0);

    // All of it is to be seen, whatever the shape of the window.
    const double distance = std::max(screen.half.y, screen.half.x / aspect) / static_cast<double>(tanHalfView);
    const double there = glm::smoothstep(0.0, 1.0, part);
    const glm::dvec3 eye = glm::mix(before.eye, screen.middle + glm::dvec3(0.0, 0.0, distance), there);
    const Pose now = poseOf(camera);
    camera.setFloorPlace(eye.x, eye.z);
    camera.setEyeHeight(eye.y);
    camera.turn(std::remainder(before.yaw * (1.0 - there) - now.yaw, glm::two_pi<double>()), before.pitch * (1.0 - there) - now.pitch);
}

bool FullView::isFree() const
{
    return !inside && part <= 0.0;
}

bool FullView::isInside() const
{
    return inside;
}

float FullView::share() const
{
    return static_cast<float>(glm::smoothstep(0.0, 1.0, part));
}
