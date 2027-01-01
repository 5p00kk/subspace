#include "crossing.hpp"

#include "engine/music/snap_echo.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace engine;

static const int snapCount = 3;
static const double force[] = {0.35, 0.75, 1.0};  // how hard each echo hits

void Crossing::start(Space goal, double untilSnap)
{
    *this = Crossing();
    isOn = true;
    intoHyperbolic = goal == Space::Hyperbolic;
    firstSnap = untilSnap;
}

bool Crossing::isUnderWay() const
{
    return isOn;
}

double Crossing::sinceSnap(int number) const
{
    return time - firstSnap - between * (number - 1);
}

double Crossing::sinceEcho(int number) const
{
    return sinceSnap(number) - static_cast<double>(SnapEcho::timeToEcho);
}

// Into hyperbolic space the new world comes last, and on the way back it comes first.
double Crossing::releaseTime() const
{
    return time - sinceEcho(snapCount) + (intoHyperbolic ? timeToBend : 0.0);
}

bool Crossing::holdsPlant() const
{
    return isOn && time < releaseTime();
}

// The first two echoes only shake the world: it gives way at once, and comes back slowly.
float Crossing::wobble() const
{
    double sum = 0.05 * glm::smoothstep(0.0, 0.4, sinceEcho(2));
    for (int i = 1; i < snapCount; ++i)
    {
        const double since = sinceEcho(i);
        sum += since < 0.0 ? 0.0 : 0.95 * force[i - 1] * (1.0 - std::exp(-since / 0.04)) * std::exp(-since / 0.25);
    }
    return static_cast<float>(sum);
}

// Each echo takes the colours away for a moment. The third time all of them are gone for about a
// second, and they only come back as we arrive.
float Crossing::gray() const
{
    const double most[] = {0.5, 0.85, 1.0};
    const double stays[] = {0.05, 0.15, 1.0};
    const double timeToReturn[] = {0.5, 0.6, 0.9};
    double result = 0.0;
    for (int i = 0; i < snapCount; ++i)
    {
        const double since = sinceEcho(i + 1);
        result = std::max(result, most[i] * glm::smoothstep(0.0, 0.08, since) * (1.0 - glm::smoothstep(0.0, timeToReturn[i], since - stays[i])));
    }
    return static_cast<float>(result);
}

void Crossing::update(double seconds, bool failed, Renderer& renderer, Music& music, float volume, RenderSettings& picture)
{
    picture.warping = isOn;
    picture.bend = picture.waveStrength = picture.rush = picture.gray = picture.remains = 0.0f;
    if (!isOn)
    {
        return;
    }

    // The first picture of the new world can take a moment, which does not count.
    const double step = std::min(seconds, 0.05);
    time += step;
    if (raised < snapCount && sinceSnap(raised + 1) >= -static_cast<double>(Hands::timeToClick))
    {
        ++raised;
        renderer.snapFingers(true);
        renderer.snapFingers(false);
    }
    if (heard < snapCount && sinceSnap(heard + 1) >= -Music::delay)
    {
        ++heard;
        music.playGroupSnap(heard, volume);
    }

    // A wave runs through the picture with every echo, and a jolt.
    double jolt = 0.0;
    for (int i = 1; i <= snapCount; ++i)
    {
        const double since = sinceEcho(i);
        if (since >= 0.0)
        {
            picture.waveAge = static_cast<float>(since);
            picture.waveStrength = static_cast<float>(1.3 * force[i - 1]);
            jolt += 1.1 * force[i - 1] * std::exp(-since / 0.09);
        }
    }
    picture.gray = gray();
    const double way = glm::clamp(sinceEcho(snapCount) / timeToBend, 0.0, 1.0);
    picture.rush = static_cast<float>(std::pow(std::sin(std::numbers::pi * way), 2.0) + jolt);

    const Space goal = intoHyperbolic ? Space::Hyperbolic : Space::Flat;
    arrived = arrived || (time >= releaseTime() && picture.space == goal);
    gaveUp = gaveUp || (!arrived && time > releaseTime() + (failed ? 0.5 : 5.0));
    sinceArrival += arrived ? step : 0.0;
    sinceGivingUp += gaveUp ? step : 0.0;

    // It starts slowly, and goes a bit too far before it settles.
    const float eased = static_cast<float>(glm::smoothstep(0.0, 1.0, way) + 0.10 * std::sin(std::numbers::pi * way) * way);
    if (intoHyperbolic)
    {
        const float back = static_cast<float>(1.0 - glm::smoothstep(0.0, 1.0, sinceGivingUp));
        picture.bend = arrived ? 0.0f : glm::mix(wobble(), 1.0f, eased) * back;
    }
    else if (arrived)
    {
        picture.bend = 1.0f - eased;
    }
    picture.remains = arrived ? static_cast<float>(1.0 - glm::smoothstep(0.0, timeToFade, sinceArrival)) : 0.0f;
    music.hush(heard > 0 && way < 1.0 && !gaveUp);  // from the first snap until we are there
    isOn = !(way >= 1.0 && sinceArrival > timeToFade) && sinceGivingUp < 1.0;
}
