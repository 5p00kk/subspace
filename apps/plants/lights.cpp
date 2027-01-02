#include "lights.hpp"

#include "engine/objects/arm.hpp"

#include <algorithm>
#include <cmath>

using namespace engine;

// From 0 for light to 1 for none, and below 0 for too much of it, some seconds after the plug gave way. The lamps already flicker while
// we tug at it, and flare up when it comes out. They are dim as it falls, and go out when it hits the floor. Then they try once more.
static float failingAt(double seconds)
{
    const double changes[][2] = {{-0.22, 0.0}, {-0.16, 0.65}, {-0.08, 0.0}, {-0.02, 0.85}, {0.05, -0.8}, {0.14, 1.0}, {0.78, 0.50}, {1.02, 1.0}, {1.10, 0.35}};  // until when, and how dark
    for (const auto& [until, dark] : changes)
    {
        if (seconds < until)
        {
            return static_cast<float>(dark > 0.0 && dark < 1.0 ? dark + 0.015 * std::sin(61.0 * seconds) : dark);
        }
    }
    return 1.0f;
}

void Lights::pull(bool dark, Renderer& renderer, Music& music, float volume)
{
    if (left > 0.0 || isFailing())
    {
        return;
    }
    if (dark)
    {
        music.playSwitch(volume);
        left = Music::delay;
    }
    else
    {
        renderer.reachForPlug();
        failing = true;
        tugged = heard = false;
        sincePull = 0.0;
        plug = plugSpeed = glm::vec3(0.0f);
        jolt = glm::dvec2(0.0);
    }
}

bool Lights::isFailing() const
{
    return failing;
}

bool Lights::holdsUs() const
{
    return failing && sinceOut() < 1.0;
}

void Lights::turnUs(Camera& camera, const Tree& terminal, double seconds)
{
    if (!holdsUs())
    {
        return;
    }

    // Up close to grab it, and then it throws us back a little.
    const bool out = sinceOut() > 0.0;
    const float distance = out ? 1.45f : 0.90f;
    const glm::vec3 beside = out ? 0.45f * plug : glm::vec3(0.0f, -0.03f, 0.0f);
    const double part = 1.0 - std::exp(-(out ? 4.5 : 13.0 * glm::smoothstep(0.0, 0.3, sincePull)) * seconds);
    const glm::dvec3 from = camera.floorOffset();
    const glm::dvec3 to = glm::mix(from, beforeCable(camera, terminal, distance, beside).place, part);
    camera.setFloorPlace(to.x, to.z);
    const glm::dvec3 way = beforeCable(camera, terminal, distance, beside).way;
    camera.turn(std::atan2(-way.x, -way.z) * part, std::atan2(way.y, std::hypot(way.x, way.z)) * part);

    // The jerk goes through our head as well.
    const double since = std::max(sinceOut(), 0.0);
    const glm::dvec2 now = out ? std::exp(-6.5 * since) * glm::dvec2(0.030 * std::sin(33.0 * since), 0.075 * std::sin(21.0 * since)) : glm::dvec2(0.0);
    camera.turn(now.x - jolt.x, now.y - jolt.y);
    jolt = now;
}

double Lights::pace() const
{
    return failing ? glm::mix(1.0, 0.12, glm::clamp(sinceOut() / Music::timeToStop, 0.0, 1.0)) : 1.0;
}

bool Lights::update(double seconds, Settings& settings, RenderSettings& picture, TerminalState& terminals, Music& music, float volume)
{
    const bool dark = picture.look == Look::Dark;
    bool wentOff = false;
    picture.outage = 0.0f;
    picture.blackout = false;
    if (failing)
    {
        sincePull += seconds;
        if (!tugged && sincePull > static_cast<double>(plugTug) - Music::delay)
        {
            tugged = true;
            music.playSwitch(0.5f * volume);
        }
        if (!heard && sinceOut() > -Music::delay)
        {
            heard = true;
            music.playPowerCut(volume);
            music.playWindDown(volume);
        }
        movePlug(static_cast<float>(std::min(seconds, 0.05)));
        picture.outage = failingAt(sinceOut());
        terminals.unplugged = plug;
        terminals.sinceSparks = static_cast<float>(sinceOut());
        terminals.power = static_cast<float>(1.0 - glm::clamp(sinceOut() / 0.35, 0.0, 1.0));
        const bool elsewhere = picture.look != Look::Lab;  // the menu can lead there
        if (isOut || elsewhere)
        {
            if (!elsewhere)
            {
                settings.growth = Growth::Mold;
                settings.place = labPlace;
                wentOff = true;
            }
            failing = isOut = false;
            quiet = 0.5;
            picture.outage = 0.0f;
            terminals.unplugged = glm::vec3(0.0f);
            terminals.sinceSparks = -1.0f;
            terminals.power = 1.0f;
        }
        else if (sinceOut() >= Music::timeToStop)
        {
            // Making the dark can take a moment, so the picture is black one frame earlier.
            isOut = picture.blackout = true;
            music.hush(true);
        }
    }
    else if (quiet > 0.0)
    {
        quiet -= std::min(seconds, 0.05);
        music.hush(quiet > 0.0);
    }
    if (left > 0.0)
    {
        left -= seconds;
        if (left <= 0.0 && dark)
        {
            settings.growth = Growth::Tree;
            settings.place = labPlace;
            starting = true;
            sinceStart = 0.0;
        }
    }

    // The cord goes down with our hand, and swings back.
    const double goal = dark && left > 0.0 ? 0.16 : 0.0;
    cord += (goal - cord) * (1.0 - std::exp(-(goal > 0.0 ? 22.0 : 7.0) * seconds));
    picture.cordPull = static_cast<float>(cord);

    // Old lamps flicker twice before they burn. They wait until the plant is there.
    if (starting && !dark)
    {
        sinceStart += std::min(seconds, 0.05);
        starting = sinceStart < 0.50;
        picture.blackout = starting && (sinceStart < 0.05 || (sinceStart > 0.11 && sinceStart < 0.27) || (sinceStart > 0.33 && sinceStart < 0.46));
    }
    return wentOff;
}

double Lights::sinceOut() const
{
    return sincePull - static_cast<double>(plugOut);
}

void Lights::movePlug(float seconds)
{
    const float since = static_cast<float>(sinceOut());
    const float timeInHand = 0.15f;
    if (since < 0.0f)
    {
        const float part = static_cast<float>(sincePull - static_cast<double>(plugTug)) / 0.06f;
        plug = glm::vec3(0.0f, 0.0f, -0.022f * std::exp(-part * part));
    }
    else if (since < timeInHand)
    {
        const float part = std::sin(1.5708f * since / timeInHand);
        plug = part * glm::vec3(-0.12f, 0.03f, -0.38f);
        plugSpeed = glm::vec3(-0.75f, 1.1f, -0.15f);
    }
    else
    {
        plugSpeed.y -= 9.8f * seconds;
        plug += plugSpeed * seconds;
        const float floor = 0.045f - plugHeight;
        if (plug.y < floor)
        {
            plug.y = floor;
            plugSpeed *= glm::vec3(0.45f, -0.32f, 0.45f);
        }
    }
}
