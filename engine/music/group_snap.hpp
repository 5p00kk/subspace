#pragma once

#include <array>
#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// A group of people who snap their fingers together, like a gospel choir: fat and woody, never quite
// at the same moment, from all sides, in a small room with a warm tail. Like MusicSynth, it knows
// nothing about sound cards.
class GroupSnap
{
public:
    static constexpr int sampleRate = 48000;

    GroupSnap();

    // "stage" goes from 1, a few people, to 3, all of them.
    void start(int stage, float volume);

    // Sets the next sample for each ear.
    void next(float& left, float& right);

private:
    struct Person
    {
        float when = 0.0f;   // seconds after the first one
        float side = 0.0f;   // from -1, left, to 1
        float pitch = 0.0f;  // of the hollow hand, in Hz
        float strength = 0.0f;
        double phase = 0.0;
        double bodyPhase = 0.0;
        float smooth = 0.0f;
        float smoother = 0.0f;
    };
    static constexpr std::size_t most = 14;

    float snapOf(Person& person, float since);

    std::array<Person, most> people;
    std::size_t count = 0;
    float loudness = 0.0f;
    float tail = 0.0f;  // how much of the room is heard
    float time = 99.0f;
    std::minstd_rand random;

    // Sound that goes round in the room on several ways, which are mixed every time.
    static constexpr std::size_t ways = 4;
    std::array<std::vector<float>, ways> room;
    std::array<std::size_t, ways> position = {};
    std::array<float, ways> dull = {};
};

} // namespace engine
