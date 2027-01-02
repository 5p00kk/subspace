#pragma once

#include "engine/music/break_beat.hpp"
#include "engine/music/broken_machine.hpp"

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
    Rainy,    // steady, fast drums and a slow bass under soft chords, in a little rain: good to think to
    Synthetic,  // the chords of the calm mood, on restless synthesizers
    Deep,       // slow and dark: a bubbling synthesizer, a deep bass, soft drums and drops of water
    Velvet,     // a slow swing for the cinema: a trembling guitar and strings, and then a lonely trumpet
    Temple,     // slow, open chords, singing bowls, and now and then a deep gong
    Broken,     // the calm mood on cheap synthesizers, played by a machine that fails now and then
    Room        // no music, only a fan and small glitches, see LabRoom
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

    // A singing bowl or a gong: a few tones that do not fit together, each of them twice, so that
    // it beats slowly.
    struct Bowl
    {
        static constexpr int toneCount = 7;
        double phase[toneCount][2] = {};
        double step[toneCount][2] = {};
        float level[toneCount] = {};
        float fade[toneCount] = {};  // what is left after one sample
        float swell = 0.0f;          // seconds until the higher tones are there
        float time = 0.0f;           // since it was struck
        float pan = 0.5f;
        bool rings = false;
    };

    // One note of the melody in the broken mood, on a square wave.
    struct Beep
    {
        double phase = 0.0;
        double step = 0.0;
        float time = 9.0f;  // seconds since it started
        float level = 0.0f;
        float pan = 0.5f;
        float state[2] = {};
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
    void startJungleStep();
    Stereo playDrums();
    Stereo playSynthesizers();
    Stereo playPings();
    Stereo playDeep();
    void startDeepStep();
    Stereo playVelvet();
    void startVelvetStep();
    Stereo playTemple();
    Stereo playBroken();
    void strike(float pitch, bool gong, float loudness);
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

    // The drum break in the rain, and its bass. They share the steps and the notes of the synthesizers.
    BreakBeat breakBeat;
    float breakLevel = 0.0f;
    float breakGoal = 0.0f;
    float breakOpen = 0.02f;     // how much of its high tones is heard
    float breakOpenGoal = 0.02f;
    float breakState[2] = {};
    float breakLoud = 0.0f;      // follows it, so that the chords make room
    float chordGate = 1.0f;      // cuts the chords up
    float chordGateGoal = 1.0f;
    double rootPhase = 0.0;
    double rootStep = 0.0;
    double rootGoal = 0.0;
    float rootTime = 9.0f;
    float rootLasts = 0.5f;
    float rootLevel = 0.0f;
    float rootState = 0.0f;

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

    // The deep mood. It shares the steps and the notes of the synthesizers.
    float deep = 0.0f;  // from 0 to 1, how much of it is heard
    float bassShare = 0.0f;  // these two come and go every few bars
    float drumShare = 0.0f;
    double acidPhase = 0.0;
    double acidStep = 0.0;  // slides towards the next one
    double acidGoal = 0.0;
    float acidTime = 9.0f;
    float acidAccent = 0.0f;
    float acidState[4] = {};
    double subPhase = 0.0;
    double subStep = 0.0;
    float subTime = 9.0f;
    double kickPhase = 0.0;
    float kickTime = 9.0f;
    float kickLevel = 0.0f;
    float snareTime = 9.0f;
    float snareState[2] = {};
    float hatTime = 9.0f;
    float hatLevel = 0.0f;
    float hatState = 0.0f;

    // The velvet mood. Its steps are thirds of a beat, and it has a bass and brushes of its own.
    float velvet = 0.0f;  // from 0 to 1, how much of it is heard
    float stringState[2][2] = {};  // left and right
    double doublePhase = 0.0;
    double doubleStep = 0.0;
    float doubleTime = 9.0f;
    float doubleLevel = 0.0f;
    float brushTime = 9.0f;
    float brushState[2] = {};
    float rideTime = 9.0f;
    float rideLevel = 0.0f;
    float rideState = 0.0f;
    double hornPhase = 0.0;
    double hornStep = 0.0;  // slides towards the next one
    double hornGoal = 0.0;
    float hornTime = 9.0f;
    float hornLevel = 0.0f;
    float hornWanted = 0.0f;
    float hornState[4] = {};
    int hornNote = 3;
    int hornNotesLeft = 0;
    float fingerTime = 9.0f;
    float fingerState[2] = {};

    // The temple mood.
    float temple = 0.0f;  // from 0 to 1, how much of it is heard
    std::array<Bowl, 6> bowls;
    std::size_t nextBowl = 0;
    double nextBowlTime = 0.0;
    double nextGongTime = 0.0;

    // The broken mood.
    float broken = 0.0f;  // from 0 to 1, how much of it is heard
    BrokenMachine machine;
    std::array<Beep, 4> beeps;
    std::size_t nextBeep = 0;
    int beepsLeft = 0;    // the last note hangs, and comes again
    double nextBeepTime = 0.0;
    float squareState[2][2] = {};  // left and right

    std::vector<float> repeats[2];  // an echo on the beat, from ear to ear
    std::size_t repeatPosition = 0;
    float repeatState[2] = {};
};

} // namespace engine
