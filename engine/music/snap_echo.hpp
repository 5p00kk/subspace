#pragma once

#include <cstddef>
#include <vector>

namespace engine
{

// What comes back of the snaps that lead into another space. After a snap it is quiet for a moment,
// and then it comes back once: the first time as a bent echo, the second time louder and with a
// thump, and the third time everything gives way with a boom and the whole room groans. Like
// MusicSynth, it knows nothing about sound cards.
class SnapEcho
{
public:
    static constexpr int sampleRate = 48000;
    static constexpr float timeToEcho = 0.5f;  // seconds after the snap

    SnapEcho();

    // Call it together with a snap. "stage" goes from 1 to 3.
    void start(int newStage, float volume);

    // "snap" is the next sample of the snaps themselves. Adds what comes back of them.
    void addTo(float& left, float& right, float snap);

private:
    float played(float delay) const;
    float thump(float since);
    float groan(float since);

    int stage = 0;
    float loudness = 0.0f;
    float time = 99.0f;       // seconds since the last snap
    std::vector<float> tape;  // the last second of snaps, overloaded
    std::size_t position = 0;
    float dull[2] = {};
    float rumble[2] = {};
    double thumpPhase = 0.0;
    double groanPhase[3] = {};
    float groanState[2] = {};
};

} // namespace engine
