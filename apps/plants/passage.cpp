#include "passage.hpp"

#include "plants.hpp"
#include "settings.hpp"

#include "engine/core/walker.hpp"
#include "engine/objects/ground.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

using namespace engine;

// Which way a direction goes, in radians: to the left, and up.
static glm::dvec2 anglesOf(const glm::dvec3& way)
{
    return {std::atan2(-way.x, -way.z), std::atan2(way.y, std::hypot(way.x, way.z))};
}

void Passage::start(int place, const Camera& camera, const RenderSettings& picture, Music& music, float volume)
{
    if (isOn)
    {
        return;
    }
    music.playBreakdown(volume);
    isOn = true;
    changed = there = arrived = false;
    time = loaded = sinceStart = 0.0;
    goal = place;
    before = picture.look;
    outside = camera;
}

std::optional<int> Passage::update(double seconds, Music& music)
{
    if (!isOn)
    {
        return {};
    }

    // Making the new place can take a moment, which does not count. The bar waits for it, and then it runs evenly.
    step = std::min(seconds, 0.05);
    time += step;
    loaded += there ? step : 0.0;
    sinceStart += arrived ? step : 0.0;
    music.hush(time > timeToCut - Music::delay && !(arrived && sinceStart > timeToRead));
    if (changed || time < timeToChange)
    {
        return {};
    }
    changed = true;
    return goal;
}

void Passage::show(Camera& camera, double aspect, RenderSettings& picture, TerminalState& terminals, Screen& screen, Music& music, float volume)
{
    screen.boot.reset();
    screen.loading.reset();
    terminals.alone = 0.0f;
    terminals.plain = false;
    if (!isOn)
    {
        return;
    }
    if (!there && changed && (picture.look != before || time > timeToChange + 8.0))
    {
        // We stand in the same spot there, on other ground.
        there = true;
        outside.setGeometry(camera.geometry());
        Walker().stand(outside, groundIn(picture.look));
    }
    if (!arrived && there && loaded >= timeToLoad)
    {
        arrived = true;
        music.playBeep(true, volume);
    }
    moveCamera(camera, picture, aspect);
    picture.brightCorners = screenCorners(camera, terminalPlace(picture.look), aspect);

    if (arrived)
    {
        const double awake = sinceStart - Music::delay;
        picture.blackAround = static_cast<float>(1.0 - glm::smoothstep(timeToRead - 0.20, timeToRead + 0.52, sinceStart) + 1.0 - glm::smoothstep(0.0, 0.30, awake));
        terminals.alone = std::min(picture.blackAround, 1.0f);
        terminals.glitch = static_cast<float>(0.4 * (1.0 - glm::smoothstep(0.05, 0.45, awake)));
        terminals.power = static_cast<float>(glm::smoothstep(0.0, 0.22, awake));
        if (sinceStart < timeToRead + timeToLeave)
        {
            screen.boot = Screen::Boot{picture.look == placeLooks[goal] ? placeNames[goal] : "No signal", std::max(awake, 0.0)};
        }
        else
        {
            camera = outside;
            picture.blackAround = 0.0f;
            isOn = false;
        }
        return;
    }
    if (time > timeToCut + timeToCollapse)
    {
        picture.blackAround = 2.0f;
        terminals.alone = terminals.power = 1.0f;
        terminals.glitch = 0.0f;
        terminals.plain = true;
        screen.loading = loaded / timeToLoad;
        return;
    }
    const double heard = time - Music::delay;
    const bool firstTime = heard > Music::firstBuzz && heard < Music::firstBuzzEnd;
    const bool secondTime = heard > Music::secondBuzz;
    terminals.glitch = firstTime ? 0.6f : secondTime ? 1.0f : 0.0f;
    picture.blackAround = static_cast<float>(glm::smoothstep(0.9 * timeToZoom, timeToCut, time) + glm::smoothstep(timeToCut, timeToCut + timeToCollapse, time));
    terminals.alone = std::min(picture.blackAround, 1.0f);
    terminals.power = static_cast<float>(1.0 - glm::clamp((time - timeToCut) / timeToCollapse, 0.0, 1.0));
}

void Passage::moveCamera(Camera& camera, const RenderSettings& picture, double aspect) const
{
    const double near = arrived ? 1.0 - glm::smoothstep(timeToRead, timeToRead + timeToLeave, sinceStart) : glm::smoothstep(0.0, timeToZoom, time);

    // How we would look at the screen from up close.
    const ScreenView view = beforeScreen(camera.geometry(), terminalPlace(picture.look), screenShare, aspect);
    Camera inside = outside;
    inside.setFloorPlace(view.place.x, view.place.z);
    inside.setEyeHeight(view.eyeHeight);
    const glm::dvec3 toScreen = inside.turning() * offsetOf(camera.geometry(), inside.view() * view.middle);

    const glm::dvec3 from = outside.floorOffset();
    camera = outside;
    camera.setFloorPlace(glm::mix(from.x, view.place.x, near), glm::mix(from.z, view.place.z, near));
    camera.setEyeHeight(glm::mix(outside.eyeHeight(), view.eyeHeight, near));
    const glm::dvec2 change = anglesOf(toScreen) - anglesOf(outside.turning() * glm::dvec3(0.0, 0.0, -1.0));
    camera.turn(std::remainder(change.x, glm::two_pi<double>()) * near, change.y * near);
}

bool Passage::isUnderWay() const
{
    return isOn;
}
