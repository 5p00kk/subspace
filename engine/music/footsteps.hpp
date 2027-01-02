#pragma once

#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// What we walk on.
enum class Ground
{
    Tiles,  // a hard, clean floor in a big room
    Sand,
    Moss,   // wet and soft
    Soft,   // hardly to be heard
    Carpet,  // a thick one: a dull thump, and the fibres that give way
    Dust,    // on the moon: fine and deep, and heard through a space suit
    Snow,    // cold and dry: it is pressed together, and scratches and creaks
    Grid     // nothing but lines: the step on tiles, on a cheap synthesizer
};

// The sound of our own feet, kept quiet: we hear a lot of it. No two steps are the same.
// Like MusicSynth, it knows nothing about sound cards.
class Footsteps
{
public:
    static constexpr int sampleRate = 48000;

    explicit Footsteps(unsigned seed);

    // One foot comes down. They take turns.
    void start(Ground newGround, float volume);

    // Adds the next sample to both ears.
    void addTo(float& left, float& right);

private:
    float between(float low, float high);
    float playStep();

    std::minstd_rand random;
    Ground ground = Ground::Tiles;
    bool leftFoot = false;
    int sample = sampleRate;  // since the step started
    float loudness = 0.0f;
    float pitch = 1.0f;       // these two differ a little with every step
    float toeDelay = 0.07f;   // seconds from the heel to the toes
    float grain = 0.0f;
    float note = 1.0f;        // the last four are only for the grid
    float heldNoise = 0.0f;
    float round = 0.0f;
    bool stutters = false;
    float low = 0.0f;
    float high[2] = {};
    double turn = 0.0;

    std::vector<float> echoes[2];
    std::size_t echoPosition[2] = {};
    float echoDull[2] = {};
};

} // namespace engine
