#pragma once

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

    // Also write what is played to a file, as plain 32-bit left and right samples.
    void startCapture(const std::string& path);
    void stopCapture();

private:
    void play();

    std::atomic<bool> stopping{false};
    std::atomic<float> wantedVolume{0.0f};
    std::atomic<Mood> wantedMood{Mood::Calm};
    std::mutex captureMutex;
    std::ofstream capture;
    std::thread thread;
};

} // namespace engine
