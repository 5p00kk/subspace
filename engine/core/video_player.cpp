#include "engine/core/video_player.hpp"

#include "engine/core/child_program.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace engine
{

static const double timePerPicture = 1.0 / 30.0;
static const std::size_t mostReady = 3;  // 7 MB each

// It sends pictures as PPM files, one after the other, because each of these says how large it is.
static pid_t startDecoder(const std::string& path, int& output)
{
    int ends[2] = {-1, -1};
    if (pipe2(ends, O_CLOEXEC) != 0)
    {
        return -1;
    }
    fcntl(ends[0], F_SETPIPE_SZ, 1 << 20);  // in few large pieces, as many small ones slow down our pictures
    const pid_t process = startProgram({"ffmpeg", "-loglevel", "error", "-threads", "2", "-stream_loop", "-1", "-i", path, "-an",
                                        "-vf", "scale=in_color_matrix=bt709,format=rgb24", "-c:v", "ppm", "-f", "image2pipe", "pipe:1"}, -1, ends[1]);
    close(ends[1]);
    output = ends[0];
    return process;
}

static bool readAll(int file, std::uint8_t* bytes, std::size_t size)
{
    while (size > 0)
    {
        const ssize_t got = ::read(file, bytes, size);
        if (got < 0 && errno == EINTR)
        {
            continue;
        }
        if (got <= 0)
        {
            return false;
        }
        bytes += got;
        size -= static_cast<std::size_t>(got);
    }
    return true;
}

// "P6", the width, the height and 255, with one space or new line after each, and then the pixels.
static std::optional<Picture> readPicture(int file)
{
    std::string words[4];
    for (std::string& word : words)
    {
        std::uint8_t letter = 0;
        while (readAll(file, &letter, 1) && letter > ' ' && word.size() < 8)
        {
            word += static_cast<char>(letter);
        }
    }
    Picture picture{std::atoi(words[1].c_str()), std::atoi(words[2].c_str()), {}};
    if (words[0] != "P6" || words[3] != "255" || picture.width < 1 || picture.height < 1 || picture.width > 8192 || picture.height > 8192)
    {
        return std::nullopt;
    }
    picture.pixels.resize(3 * static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height));
    return readAll(file, picture.pixels.data(), picture.pixels.size()) ? std::optional(std::move(picture)) : std::nullopt;
}

VideoPlayer::VideoPlayer(const std::string& path)
{
    process = startDecoder(path, output);
    thread = std::thread(&VideoPlayer::read, this);
}

VideoPlayer::~VideoPlayer()
{
    {
        const std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
    }
    changed.notify_one();
    if (process > 0)
    {
        kill(process, SIGKILL);  // so that the thread does not wait for it
    }
    thread.join();
    if (output >= 0)
    {
        close(output);
    }
    if (process > 0)
    {
        waitpid(process, nullptr, 0);
    }
}

void VideoPlayer::read()
{
    while (true)
    {
        std::optional<Picture> picture = process > 0 ? readPicture(output) : std::nullopt;
        std::unique_lock<std::mutex> lock(mutex);
        if (!picture)
        {
            ended = true;
            return;
        }
        changed.wait(lock, [this]
        {
            return stopping || ready.size() < mostReady;
        });
        if (stopping)
        {
            return;
        }
        ready.push_back(std::move(*picture));
    }
}

std::optional<Picture> VideoPlayer::update(double seconds)
{
    wait -= seconds;
    if (wait > 0.0)
    {
        return std::nullopt;
    }
    std::optional<Picture> picture;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (ready.empty())
        {
            wait = 0.0;
            return std::nullopt;
        }
        picture = std::move(ready.front());
        ready.pop_front();
    }
    changed.notify_one();
    wait = std::max(wait + timePerPicture, 0.0);  // what was missed is not made up for
    return picture;
}

bool VideoPlayer::failed() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return ended && ready.empty();
}

bool isVideo(const std::string& path)
{
    return path.ends_with(".mp4");
}

} // namespace engine
