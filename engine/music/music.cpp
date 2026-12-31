#include "engine/music/music.hpp"

#include "engine/music/music_synth.hpp"

#include <dlfcn.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

namespace engine
{

namespace
{

// The few parts of PulseAudio's "simple" interface that we use. The library is on
// practically every Linux desktop (PipeWire answers to it as well), but its headers
// often are not. Loading it while running also lets us do without it.
struct SampleFormat
{
    int format;
    std::uint32_t rate;
    std::uint8_t channels;
};

struct BufferSizes
{
    std::uint32_t maxLength;
    std::uint32_t targetLength;
    std::uint32_t beforeStart;
    std::uint32_t minimumRequest;
    std::uint32_t fragmentSize;
};

const int float32LittleEndian = 5;
const int playback = 1;
const std::uint32_t automatic = 0xFFFFFFFFu;

using OpenFunction = void* (*)(const char* server, const char* name, int direction,
                               const char* device, const char* streamName, const SampleFormat*,
                               const void* channelMap, const BufferSizes*, int* error);
using WriteFunction = int (*)(void* stream, const void* data, std::size_t bytes, int* error);
using CloseFunction = void (*)(void* stream);

struct CloseLibrary
{
    void operator()(void* library) const
    {
        dlclose(library);
    }
};

} // namespace

Music::Music()
    : thread(&Music::play, this)
{
}

Music::~Music()
{
    stopping = true;
    thread.join();
}

void Music::setVolume(float volume)
{
    wantedVolume = volume;
}

void Music::setDark(bool dark)
{
    wantedDark = dark;
}

void Music::startCapture(const std::string& path)
{
    const std::lock_guard<std::mutex> lock(captureMutex);
    capture.open(path, std::ios::binary | std::ios::trunc);
}

void Music::stopCapture()
{
    const std::lock_guard<std::mutex> lock(captureMutex);
    capture.close();
}

void Music::play()
{
    const std::unique_ptr<void, CloseLibrary> library(dlopen("libpulse-simple.so.0", RTLD_NOW));
    if (!library)
    {
        std::fprintf(stderr, "no music: PulseAudio is not installed\n");
        return;
    }
    const auto open = reinterpret_cast<OpenFunction>(dlsym(library.get(), "pa_simple_new"));
    const auto write = reinterpret_cast<WriteFunction>(dlsym(library.get(), "pa_simple_write"));
    const auto close = reinterpret_cast<CloseFunction>(dlsym(library.get(), "pa_simple_free"));
    if (open == nullptr || write == nullptr || close == nullptr)
    {
        std::fprintf(stderr, "no music: unexpected version of PulseAudio\n");
        return;
    }

    // Keep about 0.15 seconds ready: safe from gaps, and the volume still reacts fast.
    const SampleFormat format = {float32LittleEndian, MusicSynth::sampleRate, 2};
    const std::uint32_t bytesPerSecond = MusicSynth::sampleRate * 2 * sizeof(float);
    const BufferSizes sizes = {automatic, bytesPerSecond * 15 / 100, automatic, automatic, automatic};
    int error = 0;
    void* stream = open(nullptr, "engine", playback, nullptr, "ambient music", &format, nullptr,
                        &sizes, &error);
    if (stream == nullptr)
    {
        std::fprintf(stderr, "no music: cannot reach the sound server\n");
        return;
    }

    MusicSynth synth(std::random_device{}());
    std::vector<float> samples(2 * 1024);
    float volume = 0.0f;
    while (!stopping)
    {
        synth.setDark(wantedDark);
        synth.render(samples.data(), samples.size() / 2);
        const float goal = wantedVolume;
        for (std::size_t i = 0; i < samples.size(); i += 2)
        {
            volume += 0.0002f * (goal - volume);
            samples[i] *= volume;
            samples[i + 1] *= volume;
        }
        {
            const std::lock_guard<std::mutex> lock(captureMutex);
            if (capture.is_open())
            {
                capture.write(reinterpret_cast<const char*>(samples.data()),
                              static_cast<std::streamsize>(samples.size() * sizeof(float)));
            }
        }
        if (write(stream, samples.data(), samples.size() * sizeof(float), &error) < 0)
        {
            std::fprintf(stderr, "the music stopped: lost the sound server\n");
            break;
        }
    }
    close(stream);
}

} // namespace engine
