#pragma once

#include "engine/music/footsteps.hpp"
#include "engine/music/keyboard.hpp"
#include "engine/music/music_synth.hpp"

#include <atomic>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

namespace engine
{

// Plays the ambient music in the background, on its own thread.
class Music
{
public:
    // Without a sound server the program simply stays silent.
    Music();
    ~Music();
    Music(const Music&) = delete;
    Music& operator=(const Music&) = delete;

    // From 0 to 1. Changes are smoothed, so nothing clicks.
    void setVolume(float volume);

    void setMood(Mood mood);

    // The snap of two fingers, "volume" loud. It is heard this many seconds later, because some
    // sound is always prepared in advance.
    void playSnap(float volume);
    static constexpr double delay = 0.07;

    // The same, but deeper, and it sounds as if something breaks.
    void playDeepSnap(float volume);

    // A snap on the way into another space, see GroupSnap, and what comes back of it, see SnapEcho.
    // "stage" goes from 1 to 3.
    void playGroupSnap(int stage, float volume);

    // Stops the music and the sound of the room at once, and lets them come back slowly.
    void hush(bool quiet);

    // The computer breaks down, and the music with it: a buzz that slows it down, a short break, and
    // another buzz in which it winds down. Then it all stops with a clunk. What comes then is silence,
    // if the music is hushed by then.
    void playBreakdown(float volume);
    static constexpr double firstBuzz = 0.76;  // seconds after the start
    static constexpr double firstBuzzEnd = 1.08;
    static constexpr double secondBuzz = 1.52;
    static constexpr double timeToCut = 1.88;

    // The plug is pulled: it crackles, and all that is heard slows down like a tape until it stands still, and a relay lets go. What comes then is silence, if
    // the music is hushed by then.
    void playWindDown(float volume);
    static constexpr double timeToStop = 1.4;  // seconds

    // The computer comes on, or goes off.
    void playBeep(bool on, float volume);

    // An old mirror camera takes a photo, see camera_sound.hpp.
    void playShutter(float volume);

    // The power fails: a clunk, and a hum that sinks and stops.
    void playPowerCut(float volume);

    // A heavy curtain that we slip through.
    void playCloth(float volume);

    // An old, soft seat takes our weight.
    void playSeat(float volume);

    // The click of a light switch.
    void playSwitch(float volume);

    // One of our own feet comes down.
    void playStep(Ground ground, float volume);

    // A key of the computer.
    void playKey(Key key, float volume);

    // Also write what is played to a file, as plain 32-bit left and right samples.
    void startCapture(const std::string& path);
    void stopCapture();

private:
    void play();

    std::atomic<bool> stopping{false};
    std::atomic<float> wantedVolume{0.0f};
    std::atomic<Mood> wantedMood{Mood::Calm};
    std::atomic<Key> wantedKey{Key::Letter};
    std::atomic<float> wantedPress{0.0f};
    std::atomic<Ground> wantedGround{Ground::Tiles};
    std::atomic<float> wantedSnap{0.0f};  // how loud, or 0 for none
    std::atomic<bool> hushed{false};
    std::atomic<int> wantedStage{1};
    std::atomic<float> wantedGroupSnap{0.0f};
    std::atomic<float> wantedDeepSnap{0.0f};
    std::atomic<float> wantedBreakdown{0.0f};
    std::atomic<float> wantedWindDown{0.0f};
    std::atomic<float> wantedSwitch{0.0f};
    std::atomic<float> wantedPowerCut{0.0f};
    std::atomic<float> wantedCloth{0.0f};
    std::atomic<float> wantedSeat{0.0f};
    std::atomic<float> wantedStep{0.0f};
    std::atomic<float> wantedShutter{0.0f};
    std::atomic<bool> beepsUp{false};
    std::atomic<float> wantedBeep{0.0f};
    std::mutex captureMutex;
    std::ofstream capture;
    std::thread thread;
};

} // namespace engine
