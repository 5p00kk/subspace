#include "engine/music/lab_room.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace engine
{

static const double twoPi = 6.283185307179586;
static const double secondsPerSample = 1.0 / LabRoom::sampleRate;
static const float passed = static_cast<float>(secondsPerSample);

static const float fanLevel = 0.35f;  // it sounds about half as loud as at 1, and the glitches stay as they are

static float sine(double phase)
{
    return static_cast<float>(std::sin(twoPi * phase));
}

static void advance(double& phase, double pitch)
{
    phase += pitch * secondsPerSample;
    phase -= std::floor(phase);
}

static float smooth(float x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// How much a simple low-pass filter moves with every sample.
static float openingOf(float cutoff)
{
    return 1.0f - std::exp(-6.2832f * cutoff * passed);
}

LabRoom::LabRoom(unsigned seed)
    : random(seed)
{
    room[0].assign(5923, 0.0f);
    room[1].assign(7411, 0.0f);
}

float LabRoom::between(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

void LabRoom::startGlitch()
{
    glitch = static_cast<Glitch>(std::uniform_int_distribution<int>(0, static_cast<int>(Glitch::Count) - 1)(random));
    glitchTime = 0.0f;
    glitchPhase = 0.0;
    glitchLevel = between(0.6f, 1.0f);
    glitchPan = between(0.1f, 0.9f);
    glitchCount = std::uniform_int_distribution<int>(2, 6)(random);

    // All in tune with the fan, which hums an A.
    static const float pitches[] = {440.0f, 659.3f, 880.0f, 987.8f, 1318.5f, 1760.0f};
    for (float& pitch : glitchPitches)
    {
        pitch = pitches[std::uniform_int_distribution<std::size_t>(0, std::size(pitches) - 1)(random)];
    }
}

float LabRoom::playGlitch()
{
    const float t = glitchTime;
    glitchTime += passed;
    const float every = glitch == Glitch::Relay ? 0.085f : 0.065f;
    const int place = static_cast<int>(t / every);
    const float since = t - every * static_cast<float>(place);
    switch (glitch)
    {
    case Glitch::Bleeps:
        if (place >= glitchCount)
        {
            return 0.0f;
        }
        advance(glitchPhase, static_cast<double>(glitchPitches[place]));
        return 0.040f * sine(glitchPhase) * smooth(since / 0.004f) * (1.0f - smooth((since - 0.038f) / 0.010f));
    case Glitch::Relay:
        if (place >= std::min(glitchCount, 3))
        {
            return 0.0f;
        }
        return 0.10f * sine(static_cast<double>(since * (place % 2 == 0 ? 1900.0f : 1400.0f))) * std::exp(-since / 0.003f);
    case Glitch::Buzz:
    {
        // On and off without a rule, but always the same while it lasts.
        const bool on = t < 0.30f && std::sin(91.0f * t + 7.0f * glitchPitches[0]) + std::sin(57.0f * t) > 0.2f;
        advance(glitchPhase, 110.0);
        glitchState += openingOf(1100.0f) * ((on ? static_cast<float>(2.0 * glitchPhase - 1.0) : 0.0f) - glitchState);
        return 0.055f * glitchState;
    }
    default:
        advance(glitchPhase, static_cast<double>(0.5f * glitchPitches[0]));
        return 0.035f * sine(glitchPhase) * smooth(t / 0.01f) * (1.0f - smooth((t - 0.35f) / 0.02f));
    }
}

void LabRoom::render(float* samples, std::size_t frames)
{
    for (std::size_t i = 0; i < frames; ++i)
    {
        if (time >= nextGlitch)
        {
            startGlitch();
            nextGlitch = time + static_cast<double>(between(3.0f, 7.0f));
        }
        if (time >= nextSlowing)
        {
            slowingTime = 0.0;
            nextSlowing = time + static_cast<double>(between(70.0f, 130.0f));
        }
        slowingTime += secondsPerSample;
        const float slow = smooth(static_cast<float>(slowingTime / 4.0)) * (1.0f - smooth(static_cast<float>((slowingTime - 5.0) / 4.0)));
        speed = 1.0 - 0.22 * static_cast<double>(slow) + 0.002 * std::sin(0.4 * time);

        // Each of the three blades goes past with a soft "whoop": a low tone that rises and sinks
        // again, and a little air. No two blades are quite the same.
        bladeTurn += 1.35 * speed * secondsPerSample;
        if (bladeTurn >= 1.0)
        {
            bladeTurn -= 1.0;
            blade = (blade + 1) % 3;
        }
        static const float bladeLevels[3] = {1.0f, 0.90f, 0.95f};
        const float turn = static_cast<float>(bladeTurn);
        const float swing = 0.5f - 0.5f * static_cast<float>(std::cos(twoPi * bladeTurn));
        const float whoop = 0.30f + 0.70f * bladeLevels[blade] * swing;  // never quite silent
        advance(bladePhase, static_cast<double>(88.0f + 22.0f * swing) * speed);
        const float tone = 0.034f * whoop * (sine(bladePhase) + 0.45f * sine(2.0 * bladePhase) + 0.20f * sine(3.0 * bladePhase));

        // The motor hums very quietly all the time.
        advance(motorPhase, 55.0 * speed);
        const float motor = 0.008f * (sine(motorPhase) + 0.6f * sine(2.0 * motorPhase));
        const float opening = openingOf(200.0f + 90.0f * swing);
        const float value = 0.55f * glitchLevel * playGlitch();
        float out[2];
        for (int ear = 0; ear < 2; ++ear)
        {
            float* state = airState[ear];
            state[0] += opening * (between(-1.0f, 1.0f) - state[0]);
            state[1] += opening * (state[0] - state[1]);
            state[2] += openingOf(45.0f) * (state[1] - state[2]);  // takes the rumble away
            const float air = 0.30f * whoop * (state[1] - state[2]);
            const float side = ear == 0 ? 1.15f - 0.3f * turn : 0.85f + 0.3f * turn;  // from left to right

            float& wall = room[ear][roomPosition[ear]];
            roomDull[ear] += 0.25f * (wall - roomDull[ear]);
            const float direct = value * (ear == 0 ? 1.0f - glitchPan : glitchPan);
            out[ear] = fanLevel * (motor + side * (tone + air)) + direct + 0.5f * roomDull[ear];
        }
        const float back[2] = {roomDull[0], roomDull[1]};
        for (int ear = 0; ear < 2; ++ear)
        {
            room[ear][roomPosition[ear]] = 0.5f * value + 0.62f * back[1 - ear];
            roomPosition[ear] = (roomPosition[ear] + 1) % room[ear].size();
        }
        const float loudness = 1.5f * smooth(static_cast<float>(time / 3.0));
        samples[2 * i] = std::tanh(loudness * out[0]);
        samples[2 * i + 1] = std::tanh(loudness * out[1]);
        time += secondsPerSample;
    }
}

} // namespace engine
