#pragma once

#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// Plays music as if the machine was failing, but gently: with few bits, a pitch that wobbles and some distortion.
// Every few seconds it gets stuck on a short piece, leaves gaps, or slows down and catches up again.
// Like MusicSynth, it knows nothing about sound cards.
class BrokenMachine
{
public:
    static constexpr int sampleRate = 48000;

    explicit BrokenMachine(unsigned seed);

    // Changes the next sample of both ears.
    void process(float& left, float& right);

private:
    enum class Fault
    {
        None,
        Stuck,
        Gaps,
        Slow
    };

    float between(float low, float high);
    void startFault();
    float playedBack(int ear, double behind) const;

    std::minstd_rand random;
    std::vector<float> heard[2];  // the last seconds of it
    std::size_t position = 0;
    double time = 0.0;
    double nextFault = 6.0;  // seconds

    Fault fault = Fault::None;
    int faultSample = 0;  // since it began
    int pieceLength = 1;  // samples
    int pieces = 0;
    double behind = 0.0;  // how far playing lags, in samples, when it slows down
    float gate = 1.0f;    // smoothed, so that nothing clicks

    int heldFor = 0;
    float held[2] = {};
    float dull[2][2] = {};
};

} // namespace engine
