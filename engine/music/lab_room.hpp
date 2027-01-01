#pragma once

#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// The sound of the lab without any music: a big, slow fan whose blades go
// whoop, whoop, and every few seconds a small glitch of some machine. Now and then the fan itself
// slows down, as if it was about to stop, and then thinks better of it. Like MusicSynth, it knows
// nothing about sound cards.
class LabRoom
{
public:
    static constexpr int sampleRate = 48000;

    explicit LabRoom(unsigned seed);

    // Fills "frames" pairs of left and right samples, each from -1 to 1.
    void render(float* samples, std::size_t frames);

private:
    enum class Glitch
    {
        Bleeps,  // a few short, pure tones
        Relay,   // dry clicks
        Buzz,    // a loose contact
        Tone,    // one soft tone that is switched on and off
        Count
    };

    float between(float low, float high);
    void startGlitch();
    float playGlitch();

    std::mt19937 random;
    double time = 0.0;  // seconds

    double bladeTurn = 0.0;  // from 0 to 1 while one blade goes past
    int blade = 0;
    double bladePhase = 0.0;
    double motorPhase = 0.0;
    float airState[2][3] = {};
    double speed = 1.0;  // of the fan
    double nextSlowing = 42.0;
    double slowingTime = 99.0;

    Glitch glitch = Glitch::Tone;
    double nextGlitch = 4.0;
    float glitchTime = 99.0f;
    float glitchLevel = 0.0f;
    float glitchPan = 0.5f;
    int glitchCount = 0;
    float glitchPitches[8] = {};
    double glitchPhase = 0.0;
    float glitchState = 0.0f;

    std::vector<float> room[2];  // echoes of the glitches from the walls
    std::size_t roomPosition[2] = {};
    float roomDull[2] = {};
};

} // namespace engine
