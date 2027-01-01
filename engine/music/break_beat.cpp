#include "engine/music/break_beat.hpp"

#include "engine/music/music_synth.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

static const float pi = 3.14159265f;
static const int bars = 4;  // until the slices repeat

// One bar. Loudness from 0 to 9 for each sixteenth note.
static const char kicks[] = "9.7.......88....";
static const char snares[] = "....9..3.3..9..3";
static const char rides[] = "8.6.8.6.8.6.8.6.";

BreakBeat::BreakBeat(unsigned seed)
    : random(seed),
      stepLength(static_cast<std::size_t>(stepSeconds * MusicSynth::sampleRate))
{
    play();
}

float BreakBeat::between(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

void BreakBeat::play()
{
    const float rate = static_cast<float>(MusicSynth::sampleRate);
    const std::size_t length = stepLength * stepsPerBar;
    loop.assign(length, 0.0f);
    const auto levelOf = [](char c) { return c == '.' ? 0.0f : static_cast<float>(c - '0') / 9.0f; };
    for (int step = 0; step < stepsPerBar; ++step)
    {
        // A drummer, not a machine.
        const std::size_t start = static_cast<std::size_t>(step) * stepLength + static_cast<std::size_t>((step % 2 == 1 ? 0.0065f : 0.0005f) * rate + between(0.0f, 0.002f) * rate);
        const float kick = levelOf(kicks[step]) * between(0.9f, 1.0f);
        const float snare = levelOf(snares[step]) * between(0.9f, 1.0f);
        const float ride = levelOf(rides[step]) * between(0.75f, 1.0f);
        float low = 0.0f;
        float band = 0.0f;
        float dull = 0.0f;
        float wires = 0.0f;
        float turn = 0.0f;
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.34f * rate); ++i)
        {
            const float t = static_cast<float>(i) / rate;
            const float noise = between(-1.0f, 1.0f);
            float sum = 0.0f;
            if (kick > 0.0f)
            {
                turn += 2.0f * pi * (62.0f + 130.0f * std::exp(-t / 0.014f)) / rate;
                sum += kick * (0.95f * std::sin(turn) * std::exp(-t / 0.085f) + 0.30f * noise * std::exp(-t / 0.003f));
            }
            if (snare > 0.0f)
            {
                // The skin rings in two tones, and the wires rattle below it.
                const float skin = std::sin(2.0f * pi * 196.0f * t + 1.4f * std::exp(-t / 0.01f)) + 0.6f * std::sin(2.0f * pi * 331.0f * t);
                band += 0.52f * (noise - band);
                low += 0.11f * (band - low);
                wires += 0.30f * (band - low - wires);
                const float shorter = 0.45f + 0.55f * snare;
                sum += snare * (0.55f * skin * std::exp(-t / (0.055f * shorter)) + 1.25f * wires * std::exp(-t / (0.070f * shorter)));
            }
            if (ride > 0.0f)
            {
                dull += 0.5f * (noise - dull);
                sum += ride * (0.15f * (noise - dull)) * std::exp(-t / 0.045f);
            }
            loop[(start + i) % length] += sum;
        }
    }

    // A small room, and then a tape that is a bit too loud and not very good.
    std::vector<float> dry = loop;
    const float room[][2] = {{0.0113f, 0.20f}, {0.0191f, 0.16f}, {0.0297f, 0.12f}, {0.0413f, 0.085f}, {0.0571f, 0.05f}};
    for (const auto& [later, share] : room)
    {
        const std::size_t away = static_cast<std::size_t>(later * rate);
        for (std::size_t i = 0; i < length; ++i)
        {
            loop[i] += share * dry[(i + length - away) % length];
        }
    }
    float tape = 0.0f;
    for (float& sample : loop)
    {
        tape += 0.62f * (std::tanh(1.9f * sample) - tape);
        sample = std::round(tape * 512.0f) / 512.0f;
    }
}

void BreakBeat::cutTo(long step)
{
    voices[1] = voices[0];
    voices[1].goal = 0.0f;
    voices[0] = {static_cast<std::size_t>(step) * stepLength, 0.0f, 1.0f};
}

void BreakBeat::startStep(long step)
{
    if (step % 2 == 1)
    {
        return;  // a slice is two steps long
    }

    // Which slice is heard when. It is always the same, so that it soon goes unnoticed.
    static const int order[bars][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 5, 2, 6, 7}};
    cutTo(2 * order[step / stepsPerBar % bars][step % stepsPerBar / 2]);
}

float BreakBeat::next()
{
    float sum = 0.0f;
    for (Voice& voice : voices)
    {
        voice.level += std::clamp(voice.goal - voice.level, -0.008f, 0.02f);  // a few milliseconds, against clicks
        if (voice.level > 0.0f)
        {
            sum += voice.level * loop[voice.place];
            voice.place = (voice.place + 1) % loop.size();
        }
    }
    return sum;
}

} // namespace engine
