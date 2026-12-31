#pragma once

#include <array>
#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

// Composes and plays slow ambient music, one sample at a time: warm chords over a
// drone, now and then a plucked string, a little wind, and a very large echo.
// It never repeats exactly. Knows nothing about sound cards.
class MusicSynth
{
public:
    static constexpr int sampleRate = 48000;

    explicit MusicSynth(unsigned seed);

    // The gloomy mood fades in with the next chord, which then comes at once.
    void setDark(bool dark);

    // Fills "frames" pairs of left and right samples, each from -1 to 1.
    void render(float* samples, std::size_t frames);

private:
    struct Stereo
    {
        float left = 0.0f;
        float right = 0.0f;
    };

    // One held note of a chord: two slightly mistuned tones, one for each ear.
    struct Tone
    {
        double phase[2] = {};
        double step[2] = {};
        double swell = 0.0;  // slow, separate change in loudness
        double swellStep = 0.0;
    };

    // Chords take turns, so that one can fade in while others fade out.
    struct Chord
    {
        std::array<Tone, 5> tones;
        float level = 0.0f;
        float goal = 0.0f;
    };

    // A plucked string: a burst of noise going round and round in a short loop.
    struct Pluck
    {
        std::vector<float> loop;
        std::size_t position = 0;
        float last = 0.0f;
        float pan = 0.5f;
        float level = 0.0f;
    };

    struct EchoLine
    {
        std::vector<float> samples;
        std::size_t position = 0;
        float dull = 0.0f;
    };

    float between(float low, float high);
    float toneAt(double phase) const;
    bool hasSilentChord() const;
    void startChord();
    void startPluck(int note, float loudness);
    void chooseMelody();
    Stereo playChords();
    Stereo playPlucks();
    Stereo playWind();
    Stereo echo(Stereo input);

    std::mt19937 random;
    std::vector<float> wave;  // one period of the chord sound
    std::array<Chord, 6> chords;
    std::array<Pluck, 6> plucks;
    std::array<EchoLine, 8> echoLines;
    std::size_t chordNumber = 0;
    std::size_t nextPluck = 0;
    int melodyStep = 5;
    double time = 0.0;  // seconds
    double nextChordTime = 0.0;
    double nextPluckTime = 7.0;
    double dronePhase = 0.0;
    float windState[2][2] = {};
    bool gloomy = false;
};

} // namespace engine
