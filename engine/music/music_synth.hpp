#pragma once

#include <array>
#include <cstddef>
#include <random>
#include <vector>

namespace engine
{

enum class Mood
{
    Calm,
    Gloomy,   // half steps that never settle
    Rainy,    // rain, dripping leaves, and now and then a bird or a frog
    Synthetic  // the chords of the calm mood, on restless synthesizers
};

// Composes and plays slow ambient music, one sample at a time: warm chords over a
// drone, now and then a plucked string, a little wind, and a very large echo.
// It never repeats exactly. Knows nothing about sound cards.
class MusicSynth
{
public:
    static constexpr int sampleRate = 48000;

    explicit MusicSynth(unsigned seed);

    // A new mood fades in with the next chord, which then comes at once.
    void setMood(Mood newMood);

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

    // A drop that hits a leaf or a puddle, or one note of an animal: a short tone.
    struct Ping
    {
        double phase = 0.0;
        double step = 0.0;
        double bend = 0.0;   // change of "step" with every sample
        float level = 0.0f;
        float fade = 0.0f;   // what is left of the level after one sample
        float pan = 0.5f;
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
    Stereo playRain();
    Stereo playSynthesizers();
    static Stereo quieter(Stereo sound, float share);
    void startSynthStep();
    void startPing(float pitch, float endPitch, float seconds, float loudness, float pan);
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
    Mood mood = Mood::Calm;

    std::array<Ping, 24> pings;
    std::size_t nextPing = 0;
    float rain = 0.0f;  // from 0 to 1, how much of it is heard
    float rainState[2][3] = {};
    double nextDropTime = 0.0;
    double nextCallTime = 0.0;
    int callsLeft = 0;
    bool frog = false;
    float callPitch = 0.0f;
    float callPan = 0.5f;

    // The synthesizers. Times are in seconds since the last note started.
    float synthetic = 0.0f;  // from 0 to 1, how much of them is heard
    int heldNotes[5] = {};   // of the newest chord
    long synthStep = 0;      // sixteenth notes since the start
    double nextStepTime = 0.0;
    double sequencePhase = 0.0;
    double sequenceStep = 0.0;
    float sequenceTime = 9.0f;
    float sequenceState[2] = {};
    double bassPhase = 0.0;
    double bassStep = 0.0;
    float bassTime = 9.0f;
    float bassState[2] = {};
    double leadPhase = 0.0;
    double leadStep = 0.0;
    float leadTime = 9.0f;
    float leadState = 0.0f;
    float padState[2][2] = {};  // left and right
};

} // namespace engine
