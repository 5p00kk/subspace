#pragma once

#include "engine/music/music.hpp"
#include "engine/rendering/renderer.hpp"

// The way between flat and hyperbolic space. Both hands snap three times, and each time it is quiet
// for a moment. Then the first echo shakes the world, the second one shakes it harder, and the third
// time it bends all the way.
//
// While it bends we are still in flat space, see RenderSettings::bend. The real hyperbolic one only
// takes its place once it looks the same, and the plant that belongs there has all that time to
// grow. On the way back it is the other way round.
class Crossing
{
public:
    // The hands are about to snap for the first time, in this many seconds. The hands are moved
    // without us, but it is heard from here.
    void start(engine::Space goal, double untilSnap);

    // Call once per frame, after the picture has got its space. "failed" is whether the plant could
    // not grow there.
    void update(double seconds, bool failed, engine::Renderer& renderer, engine::Music& music, float volume, engine::RenderSettings& picture);

    bool isUnderWay() const;

    // Whether the new plant has to wait.
    bool holdsPlant() const;

private:
    double sinceSnap(int number) const;
    double sinceEcho(int number) const;
    double releaseTime() const;
    float wobble() const;
    float gray() const;

    // Seconds.
    static constexpr double between = 1.5;
    static constexpr double timeToBend = 1.8;
    static constexpr double timeToFade = 0.5;

    bool isOn = false;
    bool intoHyperbolic = false;
    bool arrived = false;
    bool gaveUp = false;
    double firstSnap = 0.0;
    double time = 0.0;
    double sinceArrival = 0.0;
    double sinceGivingUp = 0.0;
    int raised = 1;  // snaps the hands have begun
    int heard = 0;
};
