#pragma once

#include "engine/core/gl.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace engine
{

// Records what is on screen, with sound, or a row of other pictures, into a video that phones and WhatsApp can
// play: MP4 with H.264 and AAC, 30 pictures a second. The encoding is
// done by the separate program "ffmpeg", on a thread of its own.
class Recorder
{
public:
    // Where the sound comes from: "start" is told a file to write 32-bit float samples to,
    // left and right in turn, 48000 of each a second. Leave both empty for a silent video.
    struct Sound
    {
        std::function<void(const std::string& path)> start;
        std::function<void()> stop;
    };

    struct Format
    {
        std::string name = "engine";  // what the files begin with
        int width = 1280;             // at most
        int height = 720;
        std::size_t longestQueue = 45;  // pictures that wait for ffmpeg; 45 of that size take about 160 MB
        int quality = 23;               // less is better, and makes bigger files
        int megabitsPerSecond = 4;      // at most
        int threads = 0;                // for ffmpeg, which needs more memory with more of them; 0 leaves that to it
    };

    // Videos go into "folder", which is made if needed.
    explicit Recorder(std::string folder) : Recorder(std::move(folder), Sound(), Format()) {}
    Recorder(std::string folder, Sound sound) : Recorder(std::move(folder), std::move(sound), Format()) {}
    Recorder(std::string folder, Sound sound, Format format);
    ~Recorder();  // finishes a running recording first
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    void start(int width, int height, double now);
    void stop();
    bool recording() const;

    // Call every frame, when the scene is drawn but the menu is not.
    void capture(int width, int height, double now);

    // Instead of that: one more picture, from a framebuffer without multisampling. It has the size that start() was told.
    // Only call it if there is room, or the video stutters.
    void addPicture(GLuint framebuffer);
    bool hasRoom() const;
    double length() const;  // of the video so far, in seconds

    // What to tell the user: progress, the finished file, or what went wrong.
    std::string status(double now) const;

    // The path of a video, once after it is finished. Otherwise empty.
    std::string takeSaved();

private:
    using Pixels = std::shared_ptr<std::vector<std::uint8_t>>;

    // A picture on its way from the graphics card. Fetching it a little later avoids
    // having to wait for it.
    struct Transfer
    {
        GLuint buffer = 0;
        int repeats = 0;  // how many frames of the video show it; 0 if unused
    };

    Transfer& nextOne(int repeats);
    void read(GLuint framebuffer, int width, int height, const Transfer& transfer);
    void collect(Transfer& transfer);
    void encode(std::string name);  // runs on the thread
    void setMessage(const std::string& text);

    std::string folder;
    Sound sound;
    Format format;
    bool active = false;
    double startTime = 0.0;
    std::int64_t framesTaken = 0;
    int videoWidth = 0;
    int videoHeight = 0;

    GLuint framebuffers[2] = {};  // full size, video size
    GLuint pictures[2] = {};
    int fullWidth = 0;
    int fullHeight = 0;
    Transfer transfers[3];
    std::size_t nextTransfer = 0;

    std::thread thread;
    std::atomic<bool> finished{true};
    mutable std::mutex mutex;  // guards everything below
    std::condition_variable changed;
    std::deque<Pixels> queue;
    bool complete = false;  // no more pictures will come
    std::string message;
    std::string saved;
};

} // namespace engine
