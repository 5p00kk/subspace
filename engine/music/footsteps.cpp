#include "engine/music/footsteps.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

namespace
{

// How a ground sounds. Times are in seconds and pitches in hertz.
struct Surface
{
    float loudness;     // makes them all about equally loud
    float thump;        // the weight of the body: how loud
    float thumpPitch;
    float thumpFade;
    float rub;          // the sole on the ground: a dull noise
    float rubLow;       // it lies between these two pitches
    float rubHigh;
    float rubRise;
    float rubFade;
    float grains;       // small crumbs that crackle: how loud
    float grainCount;   // in a second
    float toes;         // how loud they are, beside the heel
    float echo;         // what the walls send back
    float echoKeep;     // how much of it is left after each time
};

const Surface surfaces[] = {
    {1.35f, 0.50f, 105.0f, 0.030f, 0.55f, 250.0f, 1500.0f, 0.002f, 0.016f, 0.00f, 0.0f, 0.55f, 0.16f, 0.45f},      // tiles
    {0.84f, 0.20f, 70.0f, 0.045f, 0.36f, 350.0f, 1900.0f, 0.030f, 0.060f, 0.50f, 420.0f, 0.80f, 0.00f, 0.0f},      // sand
    {1.06f, 0.50f, 75.0f, 0.050f, 0.60f, 120.0f, 750.0f, 0.014f, 0.050f, 0.55f, 90.0f, 0.60f, 0.00f, 0.0f},        // moss
    {1.02f, 0.70f, 65.0f, 0.050f, 0.50f, 80.0f, 380.0f, 0.010f, 0.035f, 0.00f, 0.0f, 0.45f, 0.06f, 0.40f},         // soft
    {0.81f, 0.85f, 68.0f, 0.040f, 0.62f, 60.0f, 460.0f, 0.009f, 0.050f, 0.00f, 0.0f, 0.40f, 0.00f, 0.0f},         // carpet
    {0.76f, 0.75f, 58.0f, 0.055f, 0.55f, 110.0f, 620.0f, 0.020f, 0.070f, 0.45f, 700.0f, 0.70f, 0.00f, 0.0f},     // dust
    {0.52f, 0.34f, 72.0f, 0.045f, 0.20f, 480.0f, 3000.0f, 0.045f, 0.085f, 1.05f, 330.0f, 0.90f, 0.00f, 0.0f},      // snow
    {0.80f, 0.55f, 110.0f, 0.032f, 0.50f, 250.0f, 1500.0f, 0.002f, 0.014f, 0.00f, 0.0f, 0.50f, 0.20f, 0.50f},      // grid
};

// How much a simple low-pass filter moves with every sample.
float openingOf(float cutoff)
{
    return 1.0f - std::exp(-6.2832f * cutoff / static_cast<float>(Footsteps::sampleRate));
}

} // namespace

Footsteps::Footsteps(unsigned seed)
    : random(seed)
{
    echoes[0].assign(4337, 0.0f);
    echoes[1].assign(5779, 0.0f);
}

float Footsteps::between(float lowest, float highest)
{
    return std::uniform_real_distribution<float>(lowest, highest)(random);
}

void Footsteps::start(Ground newGround, float volume)
{
    ground = newGround;
    leftFoot = !leftFoot;
    sample = 0;
    turn = 0.0;
    loudness = 0.9f * volume * between(0.75f, 1.0f);
    pitch = (leftFoot ? 0.97f : 1.03f) * between(0.93f, 1.07f);
    toeDelay = between(0.060f, 0.085f);

    // Low notes that fit the music: A, G, C and D.
    const float notes[] = {1.0f, 0.891f, 1.189f, 0.667f};
    note = notes[std::uniform_int_distribution<int>(0, 3)(random)];
    stutters = between(0.0f, 1.0f) < 0.12f;
}

float Footsteps::playStep()
{
    const float rate = static_cast<float>(sampleRate);
    const float seconds = static_cast<float>(sample) / rate;
    if (seconds > 0.45f)
    {
        return 0.0f;
    }
    ++sample;
    const Surface& surface = surfaces[static_cast<int>(ground)];

    // The heel comes down first, and the toes follow.
    const auto touch = [&surface](float since)
    {
        return since < 0.0f ? 0.0f : std::min(since / surface.rubRise, 1.0f) * std::exp(-std::max(since - surface.rubRise, 0.0f) / surface.rubFade);
    };
    const float contact = touch(seconds) + surface.toes * touch(seconds - toeDelay);

    grain *= 0.988f;
    if (between(0.0f, rate) < surface.grainCount)
    {
        grain = between(0.3f, 1.0f);
    }
    const bool grid = ground == Ground::Grid;
    heldNoise = !grid || sample % 12 == 0 ? between(-1.0f, 1.0f) : heldNoise;
    const float noise = heldNoise * contact * (surface.rub + surface.grains * grain);
    const float opening = openingOf(surface.rubHigh * pitch);
    high[0] += opening * (noise - high[0]);
    high[1] += opening * (high[0] - high[1]);
    low += openingOf(surface.rubLow * pitch) * (high[1] - low);

    if (grid)
    {
        // A short square wave, rounded off a little. Now and then it hangs, and comes three times.
        const float since = stutters ? std::fmod(seconds, 0.055f) : seconds;
        const float weaker = stutters ? (seconds < 0.165f ? 1.0f - 4.0f * seconds : 0.0f) : 1.0f;
        turn += static_cast<double>(surface.thumpPitch * note / rate);
        const float square = std::fmod(turn, 1.0) < 0.5 ? 1.0f : -1.0f;
        round += openingOf(900.0f) * (square * weaker * std::min(since / 0.002f, 1.0f) * std::exp(-since / surface.thumpFade) - round);
        return surface.loudness * loudness * (1.3f * (high[1] - low) + 0.5f * surface.thump * round) * std::min((0.45f - seconds) / 0.05f, 1.0f);
    }

    turn += static_cast<double>(surface.thumpPitch * pitch * (1.0f + 0.5f * std::exp(-seconds / 0.012f)) / rate);
    const float thump = surface.thump * static_cast<float>(std::sin(6.283185307 * turn)) * std::min(seconds / 0.003f, 1.0f) * std::exp(-seconds / surface.thumpFade);
    return surface.loudness * loudness * (1.6f * (high[1] - low) + 0.5f * thump) * std::min((0.45f - seconds) / 0.05f, 1.0f);
}

void Footsteps::addTo(float& left, float& right)
{
    const Surface& surface = surfaces[static_cast<int>(ground)];
    const float step = playStep();
    const float side = leftFoot ? 0.12f : -0.12f;
    float back[2];
    for (int ear = 0; ear < 2; ++ear)
    {
        echoDull[ear] += openingOf(1300.0f) * (echoes[ear][echoPosition[ear]] - echoDull[ear]);
        back[ear] = echoDull[ear];
    }
    for (int ear = 0; ear < 2; ++ear)
    {
        // From one ear to the other and back.
        echoes[ear][echoPosition[ear]] = surface.echo * step + surface.echoKeep * back[1 - ear];
        echoPosition[ear] = (echoPosition[ear] + 1) % echoes[ear].size();
    }
    left += (1.0f + side) * step + back[0];
    right += (1.0f - side) * step + back[1];
}

} // namespace engine
