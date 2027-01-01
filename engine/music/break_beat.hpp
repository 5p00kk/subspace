#pragma once

#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// A drum break for the jungle: one bar of an acoustic kit, which is played once into memory and then cut
// into slices of an eighth note, which come back in another order.
class BreakBeat
{
public:
    static constexpr int stepsPerBar = 16;
    static constexpr double stepSeconds = 60.0 / 170.0 / 4.0;  // 170 beats a minute

    explicit BreakBeat(unsigned seed);

    // Call at the start of each sixteenth note, counted from the first.
    void startStep(long step);

    // One sample, about from -1 to 1.
    float next();

private:
    struct Voice
    {
        std::size_t place = 0;  // in the loop
        float level = 0.0f;
        float goal = 0.0f;
    };

    float between(float low, float high);
    void play();
    void cutTo(long step);

    std::mt19937 random;
    std::vector<float> loop;
    std::size_t stepLength;  // samples
    Voice voices[2];         // the newest one, and the one that fades out
};

} // namespace engine
