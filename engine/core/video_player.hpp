#pragma once

#include "engine/core/screenshot.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <sys/types.h>

namespace engine
{

// Plays a video without its sound, over and over. "ffmpeg" takes it apart, and a thread gets a few pictures ready. All
// videos are taken for 30 pictures a second, like those of Recorder.
class VideoPlayer
{
public:
    explicit VideoPlayer(const std::string& path);
    ~VideoPlayer();
    VideoPlayer(const VideoPlayer&) = delete;
    VideoPlayer& operator=(const VideoPlayer&) = delete;

    // Call once per frame. Returns the next picture once it is time for it.
    std::optional<Picture> update(double seconds);

    bool failed() const;  // there is nothing more to come

private:
    void read();  // runs on the thread

    pid_t process = -1;
    int output = -1;  // of ffmpeg
    double wait = 0.0;  // seconds until the next picture
    std::thread thread;
    mutable std::mutex mutex;  // guards everything below
    std::condition_variable changed;
    std::deque<Picture> ready;
    bool stopping = false;
    bool ended = false;
};

bool isVideo(const std::string& path);

} // namespace engine
