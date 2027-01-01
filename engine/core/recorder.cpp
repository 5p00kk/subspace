#include "engine/core/recorder.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <sstream>
#include <utility>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace engine
{

static const int framesPerSecond = 30;

static bool isInstalled(const std::string& program)
{
    const char* path = std::getenv("PATH");
    std::istringstream folders(path != nullptr ? path : "");
    for (std::string folder; std::getline(folders, folder, ':');)
    {
        if (access((folder + "/" + program).c_str(), X_OK) == 0)
        {
            return true;
        }
    }
    return false;
}

// Starts a program that reads "input" as its standard input. Returns -1 if that fails.
static pid_t startProgram(const std::vector<std::string>& words, int input)
{
    std::vector<char*> arguments;
    for (const std::string& word : words)
    {
        arguments.push_back(const_cast<char*>(word.c_str()));
    }
    arguments.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    if (input >= 0)
    {
        posix_spawn_file_actions_adddup2(&actions, input, STDIN_FILENO);
    }
    else
    {
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    }
    pid_t process = -1;
    const int error = posix_spawnp(&process, arguments[0], &actions, nullptr, arguments.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    return error == 0 ? process : -1;
}

static bool succeeds(pid_t process)
{
    int result = 0;
    while (process > 0 && waitpid(process, &result, 0) < 0)
    {
        if (errno != EINTR)
        {
            return false;
        }
    }
    return process > 0 && WIFEXITED(result) && WEXITSTATUS(result) == 0;
}

static bool writeAll(int file, const std::vector<std::uint8_t>& bytes)
{
    std::size_t done = 0;
    while (done < bytes.size())
    {
        const ssize_t written = write(file, bytes.data() + done, bytes.size() - done);
        if (written < 0 && errno == EINTR)
        {
            continue;
        }
        if (written <= 0)
        {
            return false;
        }
        done += static_cast<std::size_t>(written);
    }
    return true;
}

Recorder::Recorder(std::string outputFolder, Sound soundSource, Format videoFormat)
    : folder(std::move(outputFolder)),
      sound(std::move(soundSource)),
      format(std::move(videoFormat))
{
    glGenFramebuffers(2, framebuffers);
    glGenRenderbuffers(2, pictures);
    for (Transfer& transfer : transfers)
    {
        glGenBuffers(1, &transfer.buffer);
    }
}

Recorder::~Recorder()
{
    stop();
    if (thread.joinable())
    {
        thread.join();
    }
    for (Transfer& transfer : transfers)
    {
        glDeleteBuffers(1, &transfer.buffer);
    }
    glDeleteRenderbuffers(2, pictures);
    glDeleteFramebuffers(2, framebuffers);
}

bool Recorder::recording() const
{
    return active;
}

void Recorder::setMessage(const std::string& text)
{
    const std::lock_guard<std::mutex> lock(mutex);
    message = text;
}

std::string Recorder::status(double now) const
{
    if (active)
    {
        const int seconds = static_cast<int>(now - startTime);
        char text[48];
        std::snprintf(text, sizeof(text), "Recording %d:%02d", seconds / 60, seconds % 60);
        return text;
    }
    const std::lock_guard<std::mutex> lock(mutex);
    return message;
}

void Recorder::start(int width, int height, double now)
{
    if (active || !finished)
    {
        return;  // the previous video is still being saved
    }
    if (thread.joinable())
    {
        thread.join();
    }
    if (!isInstalled("ffmpeg"))
    {
        setMessage("Recording needs ffmpeg:\nsudo apt install ffmpeg");
        std::fprintf(stderr, "recording needs ffmpeg: sudo apt install ffmpeg\n");
        return;
    }

    // H.264 wants even sizes.
    const double scale = std::min({1.0, static_cast<double>(format.width) / width, static_cast<double>(format.height) / height});
    videoWidth = std::max(2, 2 * static_cast<int>(std::lround(0.5 * scale * width)));
    videoHeight = std::max(2, 2 * static_cast<int>(std::lround(0.5 * scale * height)));
    fullWidth = fullHeight = 0;

    glBindRenderbuffer(GL_RENDERBUFFER, pictures[1]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, videoWidth, videoHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[1]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, pictures[1]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    for (Transfer& transfer : transfers)
    {
        transfer.repeats = 0;
        glBindBuffer(GL_PIXEL_PACK_BUFFER, transfer.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(videoWidth) * videoHeight * 4,
                     nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

    std::filesystem::create_directories(folder);
    char name[64];
    const std::time_t date = std::time(nullptr);
    std::strftime(name, sizeof(name), "-%Y-%m-%d-%H%M%S", std::localtime(&date));
    const std::string path = folder + "/" + format.name + name;

    // If ffmpeg dies, writing to it should fail, not end our program.
    std::signal(SIGPIPE, SIG_IGN);

    queue.clear();
    complete = false;
    framesTaken = 0;
    startTime = now;
    active = true;
    finished = false;
    if (sound.start)
    {
        sound.start(path + ".sound");
    }
    thread = std::thread(&Recorder::encode, this, path);
}

void Recorder::collect(Transfer& transfer)
{
    if (transfer.repeats == 0)
    {
        return;
    }
    const std::size_t size = static_cast<std::size_t>(videoWidth) * static_cast<std::size_t>(videoHeight) * 4;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, transfer.buffer);
    const void* data = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(size), GL_MAP_READ_BIT);
    if (data != nullptr)
    {
        const std::uint8_t* bytes = static_cast<const std::uint8_t*>(data);
        Pixels pixels = std::make_shared<std::vector<std::uint8_t>>(bytes, bytes + size);
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);

        const std::lock_guard<std::mutex> lock(mutex);
        if (queue.size() >= format.longestQueue)
        {
            pixels = queue.back();  // ffmpeg cannot keep up: repeat a picture to save memory
        }
        for (int i = 0; i < transfer.repeats; ++i)
        {
            queue.push_back(pixels);
        }
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    transfer.repeats = 0;
    changed.notify_one();
}

void Recorder::capture(int width, int height, double now)
{
    if (!active)
    {
        return;
    }

    // The video runs at a steady pace, however fast or slow the program is.
    const std::int64_t wanted = static_cast<std::int64_t>((now - startTime) * framesPerSecond) + 1;
    if (wanted <= framesTaken)
    {
        return;
    }
    const Transfer& transfer = nextOne(static_cast<int>(wanted - framesTaken));

    if (width != fullWidth || height != fullHeight)
    {
        fullWidth = width;
        fullHeight = height;
        glBindRenderbuffer(GL_RENDERBUFFER, pictures[0]);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[0]);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, pictures[0]);
    }

    // The window has several samples per pixel, so first merge those, then shrink.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffers[0]);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    read(framebuffers[0], width, height, transfer);
}

void Recorder::addPicture(GLuint framebuffer)
{
    if (active)
    {
        read(framebuffer, videoWidth, videoHeight, nextOne(1));
    }
}

bool Recorder::hasRoom() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return queue.size() < format.longestQueue;
}

double Recorder::length() const
{
    return static_cast<double>(framesTaken) / framesPerSecond;
}

Recorder::Transfer& Recorder::nextOne(int repeats)
{
    Transfer& transfer = transfers[nextTransfer];
    nextTransfer = (nextTransfer + 1) % std::size(transfers);
    collect(transfer);  // the oldest one, which is ready by now
    transfer.repeats = repeats;
    framesTaken += repeats;
    return transfer;
}

// If the window changed shape since the start, black bars fill the rest. OpenGL counts rows
// from the bottom and video from the top, so this also turns the picture over.
void Recorder::read(GLuint framebuffer, int width, int height, const Transfer& transfer)
{
    const double scale = std::min(static_cast<double>(videoWidth) / width, static_cast<double>(videoHeight) / height);
    const int shownWidth = std::min(videoWidth, static_cast<int>(std::lround(scale * width)));
    const int shownHeight = std::min(videoHeight, static_cast<int>(std::lround(scale * height)));
    const int left = (videoWidth - shownWidth) / 2;
    const int top = (videoHeight - shownHeight) / 2;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffers[1]);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBlitFramebuffer(0, 0, width, height, left, top + shownHeight, left + shownWidth, top,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers[1]);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, transfer.buffer);
    glReadPixels(0, 0, videoWidth, videoHeight, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Recorder::stop()
{
    if (!active)
    {
        return;
    }
    active = false;
    for (std::size_t i = 0; i < std::size(transfers); ++i)
    {
        Transfer& transfer = transfers[(nextTransfer + i) % std::size(transfers)];
        collect(transfer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, transfer.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, 0, nullptr, GL_STREAM_READ);  // gives the memory back
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    if (sound.stop)
    {
        sound.stop();
    }

    const std::lock_guard<std::mutex> lock(mutex);
    message = "Saving the video...";
    complete = true;
    changed.notify_one();
}

void Recorder::encode(std::string name)
{
    const std::string pictureFile = name + ".pictures.mp4";
    const std::string soundFile = name + ".sound";
    const std::string videoFile = name + ".mp4";

    // First the pictures alone, while recording.
    int ends[2] = {-1, -1};
    pid_t process = -1;
    if (pipe2(ends, O_CLOEXEC) == 0)
    {
        process = startProgram({"ffmpeg", "-y", "-loglevel", "error",
                                "-f", "rawvideo", "-pixel_format", "rgba",
                                "-video_size", std::to_string(videoWidth) + "x" + std::to_string(videoHeight),
                                "-framerate", std::to_string(framesPerSecond), "-i", "pipe:0",
                                "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
                                "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                                "-c:v", "libx264", "-preset", "veryfast", "-profile:v", "main",
                                "-crf", std::to_string(format.quality), "-threads", std::to_string(format.threads),
                                "-maxrate", std::to_string(format.megabitsPerSecond) + "M", "-bufsize", std::to_string(2 * format.megabitsPerSecond) + "M",
                                pictureFile}, ends[0]);
        close(ends[0]);
    }
    bool good = process > 0;
    while (true)
    {
        Pixels pixels;
        {
            std::unique_lock<std::mutex> lock(mutex);
            changed.wait(lock, [this]
            {
                return complete || !queue.empty();
            });
            if (queue.empty())
            {
                break;
            }
            pixels = queue.front();
            queue.pop_front();
        }
        good = good && writeAll(ends[1], *pixels);
    }
    if (ends[1] >= 0)
    {
        close(ends[1]);
    }
    good = succeeds(process) && good;

    // Then add the sound. "faststart" lets a phone play the file before it has all of it.
    std::error_code ignored;
    const bool hasSound = std::filesystem::file_size(soundFile, ignored) > 0 && !ignored;
    if (good)
    {
        std::vector<std::string> words = {"ffmpeg", "-y", "-loglevel", "error", "-i", pictureFile};
        if (hasSound)
        {
            words.insert(words.end(), {"-f", "f32le", "-ar", "48000", "-ac", "2", "-i", soundFile,
                                       "-map", "0:v", "-map", "1:a", "-c:a", "aac", "-b:a", "128k",
                                       "-shortest"});
        }
        words.insert(words.end(), {"-c:v", "copy", "-movflags", "+faststart", videoFile});
        good = succeeds(startProgram(words, -1));
    }
    std::filesystem::remove(pictureFile, ignored);
    std::filesystem::remove(soundFile, ignored);

    if (good)
    {
        const double megabytes = static_cast<double>(std::filesystem::file_size(videoFile, ignored)) / 1e6;
        char size[32];
        std::snprintf(size, sizeof(size), "%.1f MB", megabytes);
        const std::string file = std::filesystem::path(videoFile).filename().string();
        setMessage("Saved " + file + "\nin recordings/, " + size + (hasSound ? "" : ", no sound"));
        std::printf("saved %s (%s)\n", videoFile.c_str(), size);
    }
    else
    {
        setMessage("The video could not be saved.\nThe terminal says why.");
        std::fprintf(stderr, "ffmpeg could not make the video\n");
    }
    std::fflush(stdout);
    finished = true;
}

} // namespace engine
