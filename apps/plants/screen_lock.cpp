#include "screen_lock.hpp"

#include "engine/core/view.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

using namespace engine;

static const double timeToEnter = 0.6;  // seconds
static const double screenShare = 0.86;

// Which way a direction goes, in radians: to the left, and up.
static glm::dvec2 anglesOf(const glm::dvec3& way)
{
    return {std::atan2(-way.x, -way.z), std::atan2(way.y, std::hypot(way.x, way.z))};
}

Camera nearScreen(const Camera& outside, const Tree& terminal, double share, double aspect, double near)
{
    // How we would look at the screen from up close.
    const ScreenView view = beforeScreen(outside.geometry(), terminal, share, aspect);
    Camera inside = outside;
    inside.setFloorPlace(view.place.x, view.place.z);
    inside.setEyeHeight(view.eyeHeight);
    const glm::dvec3 toScreen = inside.turning() * offsetOf(outside.geometry(), inside.view() * view.middle);

    const glm::dvec3 from = outside.floorOffset();
    Camera camera = outside;
    camera.setFloorPlace(glm::mix(from.x, view.place.x, near), glm::mix(from.z, view.place.z, near));
    camera.setEyeHeight(glm::mix(outside.eyeHeight(), view.eyeHeight, near));
    const glm::dvec2 change = anglesOf(toScreen) - anglesOf(outside.turning() * glm::dvec3(0.0, 0.0, -1.0));
    camera.turn(std::remainder(change.x, glm::two_pi<double>()) * near, change.y * near);
    return camera;
}

void ScreenLock::enter(const Camera& camera, const Tree& terminal)
{
    if (isFree())
    {
        outside = camera;
        computer = terminal;
    }
    inside = true;
    pointing = false;
    place = glm::dvec2(0.5);
}

void ScreenLock::leave()
{
    inside = false;
}

void ScreenLock::drop()
{
    inside = false;
    part = 0.0;
}

void ScreenLock::update(Camera& camera, const glm::dvec2& look, double aspect, double seconds)
{
    if (isFree())
    {
        return;
    }
    part = std::clamp(part + (inside ? seconds : -seconds) / timeToEnter, 0.0, 1.0);
    camera = nearScreen(outside, computer, screenShare, aspect, glm::smoothstep(0.0, 1.0, part));
    if (inside && look != glm::dvec2(0.0))
    {
        // As fast as our eyes would move over it.
        const double high = 2.0 * static_cast<double>(tanHalfView) * screenShare;
        place = glm::clamp(place - look / (high * glm::dvec2(terminalScreenShape, 1.0)), 0.005, 0.995);
        pointing = true;
    }
}

bool ScreenLock::isFree() const
{
    return !inside && part <= 0.0;
}

bool ScreenLock::isInside() const
{
    return inside;
}

float ScreenLock::share() const
{
    return static_cast<float>(glm::smoothstep(0.0, 1.0, part));
}

bool ScreenLock::fits(const Camera& camera, const Tree& terminal) const
{
    return camera.geometry() == outside.geometry() && terminal.position == computer.position && terminal.yaw == computer.yaw;
}

std::optional<glm::vec2> ScreenLock::pointer() const
{
    return inside && pointing ? std::optional(glm::vec2(place)) : std::nullopt;
}

void ScreenLock::hidePointer()
{
    pointing = false;
}
