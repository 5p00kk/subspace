#include "engine/music/music.hpp"

#include "engine/music/lab_room.hpp"

#include <dlfcn.h>

#include <algorithm>
#include <cmath>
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

// A dry click with a short hollow ring, like two fingers.
class Snap
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > 0.25f)
        {
            return 0.0f;
        }
        ++sample;
        const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
        const auto ring = [seconds](float pitch, float fading)
        {
            return std::sin(6.2832f * pitch * seconds) * std::exp(-fading * seconds);
        };

        // The slap on the palm comes right after the fingers part.
        const float slap = std::max(seconds - 0.006f, 0.0f);
        smooth += 0.45f * (noise - smooth);
        const float click = 0.5f * smooth * std::exp(-420.0f * seconds) + (slap > 0.0f ? 0.9f * smooth * std::exp(-190.0f * slap) : 0.0f);
        const float room = 0.05f * smooth * std::exp(-22.0f * seconds);
        return loudness * (click + room + 0.45f * ring(1650.0f, 130.0f) + 0.30f * ring(2700.0f, 210.0f));
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    float smooth = 0.0f;
    int sample = 0;
};

// Something hard that hits its stop, "since" seconds ago.
static float knock(std::minstd_rand& random, float since, float pitch)
{
    if (since < 0.0f)
    {
        return 0.0f;
    }
    const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
    return 0.8f * noise * std::exp(-260.0f * since) + 0.5f * std::sin(6.2832f * pitch * since) * std::exp(-38.0f * since) +
           0.3f * std::sin(6.2832f * 9.3f * pitch * since) * std::exp(-120.0f * since);
}

// A light switch.
class Switch
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > 0.3f)
        {
            return 0.0f;
        }
        ++sample;
        return loudness * (0.20f * knock(random, seconds, 420.0f) + 0.45f * knock(random, seconds - 0.022f, 260.0f));
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    int sample = 0;
};

// The shutter of an old camera: it opens, a spring whirrs, and it closes.
class Shutter
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > 0.5f)
        {
            return 0.0f;
        }
        ++sample;
        const float whirr = std::sin(6.2832f * 2100.0f * seconds) * (0.5f + 0.5f * std::sin(6.2832f * 95.0f * seconds)) * std::exp(-22.0f * seconds);
        return loudness * (0.40f * knock(random, seconds, 520.0f) + 0.25f * knock(random, seconds - 0.012f, 900.0f) + 0.035f * whirr +
                           0.50f * knock(random, seconds - 0.095f, 340.0f));
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    int sample = 0;
};

// The same snap, but deeper, with a short thump of bass. And it breaks: the click is overloaded
// and falls apart into a few more.
class DeepSnap
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        turn = 0.0f;
    }

    float next()
    {
        const float rate = static_cast<float>(MusicSynth::sampleRate);
        const float seconds = static_cast<float>(sample) / rate;
        if (loudness <= 0.0f || seconds > 0.4f)
        {
            return 0.0f;
        }
        ++sample;
        const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
        smooth += 0.24f * (noise - smooth);

        // Where it breaks, in seconds, and how hard.
        const float breaks[][2] = {{0.0f, 0.6f}, {0.006f, 1.2f}, {0.021f, 0.65f}, {0.034f, 0.45f}, {0.056f, 0.28f}};
        float click = 0.0f;
        for (const auto& [start, strength] : breaks)
        {
            const float since = seconds - start;
            if (since > 0.0f)
            {
                click += strength * (1.5f * smooth * std::exp(-210.0f * since) +
                                     0.40f * std::sin(6.2832f * 720.0f * since) * std::exp(-120.0f * since) +
                                     0.25f * std::sin(6.2832f * 1180.0f * since) * std::exp(-180.0f * since));
            }
        }
        turn += 6.2832f * (62.0f + 85.0f * std::exp(-38.0f * seconds)) / rate;
        const float thump = std::sin(turn) * std::exp(-17.0f * seconds);
        const float room = 0.06f * smooth * std::exp(-20.0f * seconds);
        return loudness * (0.60f * std::tanh(2.2f * click) + 0.42f * thump + room);
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    float smooth = 0.0f;
    float turn = 0.0f;
    int sample = 0;
};

// Rocks that fall: a heavy one first, then smaller ones that bounce and roll, over a rumble.
class Rocks
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        std::uniform_real_distribution<float> anywhere(0.0f, 1.0f);
        float time = 0.0f;
        for (int i = 0; i < rockCount; ++i)
        {
            // Every time different, and closer together towards the end like bouncing things.
            const float later = static_cast<float>(i) / static_cast<float>(rockCount);
            Rock& rock = rocks[i];
            rock.start = time;
            rock.pitch = i == 0 ? 75.0f : (130.0f + 490.0f * later) * (0.7f + 0.6f * anywhere(random));
            rock.strength = i == 0 ? 1.0f : (0.35f + 0.45f * anywhere(random)) * (1.0f - 0.8f * later);
            time += (0.04f + 0.13f * anywhere(random)) * (1.0f - 0.5f * later);
        }
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > 1.8f)
        {
            return 0.0f;
        }
        ++sample;
        const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
        low += 0.030f * (noise - low);
        high += 0.22f * (noise - high);
        float sum = 1.6f * low * std::exp(-3.2f * seconds);
        for (const Rock& rock : rocks)
        {
            const float since = seconds - rock.start;
            if (since > 0.0f && since < 0.4f)
            {
                // Stone is hard but dull: tones that do not fit together, and gone at once.
                const float turn = 6.2832f * rock.pitch * since;
                const float fading = 14.0f + 0.10f * rock.pitch;
                sum += rock.strength * (0.42f * std::sin(turn) * std::exp(-fading * since) +
                                        0.24f * std::sin(2.76f * turn) * std::exp(-2.0f * fading * since) +
                                        0.90f * high * std::exp(-4.0f * fading * since));
            }
        }
        return loudness * std::tanh(sum) * std::min((1.8f - seconds) / 0.2f, 1.0f);
    }

private:
    struct Rock
    {
        float start = 0.0f;  // seconds
        float pitch = 0.0f;
        float strength = 0.0f;
    };
    static constexpr int rockCount = 13;
    std::minstd_rand random{std::random_device{}()};
    Rock rocks[rockCount];
    float loudness = 0.0f;
    float low = 0.0f;
    float high = 0.0f;
    int sample = 0;
};

class Passage
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        turn = 0.0;
        music = 0.0f;
    }

    // How much of the music is left.
    float musicShare() const
    {
        return music;
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        const float white = static_cast<float>(Music::timeToWhite);
        if (loudness <= 0.0f || seconds > white)
        {
            music += (1.0f - music) / (0.7f * static_cast<float>(MusicSynth::sampleRate));
        }
        if (loudness <= 0.0f || seconds > white + 2.0f)
        {
            return 0.0f;
        }
        ++sample;

        // A heavy switch: it snaps over, and hits its stop a little later.
        const float click = 0.55f * knock(random, seconds, 190.0f) + 0.75f * knock(random, seconds - 0.055f, 120.0f);

        // The ringing in the ears: two high tones close together.
        const float silence = static_cast<float>(Music::timeToRing);
        const float rise = std::clamp((seconds - silence) / (white - silence), 0.0f, 1.0f);
        const float fade = std::exp(-3.5f * std::max(seconds - white, 0.0f)) * std::min((white + 2.0f - seconds) / 0.2f, 1.0f);
        turn += 6.283185307 * (1500.0 + 1500.0 * static_cast<double>(rise)) / static_cast<double>(MusicSynth::sampleRate);
        const float ringing = static_cast<float>(std::sin(turn) + 0.6 * std::sin(1.004 * turn) + 0.25 * std::sin(0.5 * turn));
        return loudness * (click + 0.16f * rise * rise * fade * ringing);
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    float music = 1.0f;
    double turn = 0.0;
    int sample = 0;
};

// The power fails: a heavy clunk, and everything that hummed winds down.
class PowerCut
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        turn = 0.0;
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        const float length = 1.9f;
        if (loudness <= 0.0f || seconds > length)
        {
            return 0.0f;
        }
        ++sample;
        const float click = 0.7f * knock(random, seconds, 150.0f) + 0.4f * knock(random, seconds - 0.07f, 90.0f);
        const float left = 1.0f - seconds / length;
        turn += 6.283185307 * static_cast<double>(24.0f + 96.0f * left * left) / static_cast<double>(MusicSynth::sampleRate);
        const float hum = static_cast<float>(std::sin(turn) + 0.45 * std::sin(2.0 * turn) + 0.25 * std::sin(3.0 * turn) + 0.10 * std::sin(7.0 * turn));
        return loudness * (click + 0.20f * left * std::min(seconds / 0.02f, 1.0f) * hum);
    }

private:
    std::minstd_rand random;
    float loudness = 0.0f;
    double turn = 0.0;
    int sample = 0;
};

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

void Music::setMood(Mood mood)
{
    wantedMood = mood;
}

void Music::playSnap(float volume)
{
    wantedSnap = volume;
}

void Music::playDeepSnap(float volume)
{
    wantedDeepSnap = volume;
}

void Music::playPassage(float volume)
{
    wantedPassage = volume;
}

void Music::playShutter(float volume)
{
    wantedShutter = volume;
}

void Music::playSwitch(float volume)
{
    wantedSwitch = volume;
}

void Music::playPowerCut(float volume)
{
    wantedPowerCut = volume;
}

void Music::playRocks(float volume)
{
    wantedRocks = volume;
}

void Music::playStep(Ground ground, float volume)
{
    wantedGround = ground;
    wantedStep = volume;
}

void Music::playKey(Key key, float volume)
{
    wantedKey = key;
    wantedPress = volume;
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

// Makes every place about equally loud, and quieter than what we do ourselves. These were measured:
// the music of the cave is softer than the others. The fan in the lab is meant to stay a bit quieter.
static float loudnessOf(Mood mood)
{
    switch (mood)
    {
    case Mood::Room:
        return 2.14f;
    case Mood::Deep:
        return 1.23f;
    default:
        return 0.67f;
    }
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

    // Keep this much ready: safe from gaps, and still fast enough for the keys we press.
    const SampleFormat format = {float32LittleEndian, MusicSynth::sampleRate, 2};
    const std::uint32_t frameBytes = 2 * sizeof(float);
    const BufferSizes sizes = {automatic, static_cast<std::uint32_t>(delay * MusicSynth::sampleRate) * frameBytes, automatic, automatic, automatic};
    int error = 0;
    void* stream = open(nullptr, "engine", playback, nullptr, "ambient music", &format, nullptr,
                        &sizes, &error);
    if (stream == nullptr)
    {
        std::fprintf(stderr, "no music: cannot reach the sound server\n");
        return;
    }

    MusicSynth synth(std::random_device{}());
    LabRoom room(std::random_device{}());
    std::vector<float> samples(2 * 512);
    std::vector<float> roomSamples(samples.size());
    float musicLoudness = loudnessOf(Mood::Calm);
    float musicGoal = musicLoudness;
    float roomShare = 0.0f;  // from 0, only music, to 1, only the room
    float volume = 0.0f;
    Snap snap;
    DeepSnap deepSnap;
    Passage passage;
    Switch lightSwitch;
    Shutter shutter;
    Rocks rocks;
    PowerCut powerCut;
    Footsteps footsteps(std::random_device{}());
    Keyboard keyboard(std::random_device{}());
    while (!stopping)
    {
        // The music stands still while only the room is heard, and the other way round.
        const Mood mood = wantedMood;
        const float roomGoal = mood == Mood::Room ? 1.0f : 0.0f;
        if (mood != Mood::Room)
        {
            synth.setMood(mood);
            musicGoal = loudnessOf(mood);
        }
        if (roomShare < 1.0f || roomGoal < 1.0f)
        {
            synth.render(samples.data(), samples.size() / 2);
        }
        if (roomShare > 0.0f || roomGoal > 0.0f)
        {
            room.render(roomSamples.data(), roomSamples.size() / 2);
        }
        const float goal = wantedVolume;
        const float loudness = wantedSnap.exchange(0.0f);
        if (loudness > 0.0f)
        {
            snap.start(loudness);
        }
        const float passing = wantedPassage.exchange(0.0f);
        if (passing > 0.0f)
        {
            passage.start(passing);
        }
        const float falling = wantedRocks.exchange(0.0f);
        if (falling > 0.0f)
        {
            rocks.start(falling);
        }
        const float failing = wantedPowerCut.exchange(0.0f);
        if (failing > 0.0f)
        {
            powerCut.start(failing);
        }
        const float shooting = wantedShutter.exchange(0.0f);
        if (shooting > 0.0f)
        {
            shutter.start(shooting);
        }
        const float switching = wantedSwitch.exchange(0.0f);
        if (switching > 0.0f)
        {
            lightSwitch.start(switching);
        }
        const float stepping = wantedStep.exchange(0.0f);
        if (stepping > 0.0f)
        {
            footsteps.start(wantedGround, stepping);
        }
        const float pressing = wantedPress.exchange(0.0f);
        if (pressing > 0.0f)
        {
            keyboard.press(wantedKey, pressing);
        }
        const float deep = wantedDeepSnap.exchange(0.0f);
        if (deep > 0.0f)
        {
            deepSnap.start(deep);
        }
        for (std::size_t i = 0; i < samples.size(); i += 2)
        {
            volume += 0.0002f * (goal - volume);
            const float roomChange = 1.0f / (1.5f * static_cast<float>(MusicSynth::sampleRate));
            roomShare += std::clamp(roomGoal - roomShare, -roomChange, roomChange);
            musicLoudness += 0.00002f * (musicGoal - musicLoudness);  // as slow as the chords change
            for (std::size_t ear = 0; ear < 2; ++ear)
            {
                samples[i + ear] = (1.0f - roomShare) * musicLoudness * samples[i + ear] + roomShare * loudnessOf(Mood::Room) * roomSamples[i + ear];
            }
            const float loud = passage.next() + lightSwitch.next() + shutter.next() + rocks.next() + powerCut.next() + keyboard.next();
            const float music = volume * passage.musicShare();
            const float click = snap.next();          // the left hand
            const float deepClick = deepSnap.next();  // the right one
            samples[i] = samples[i] * music + loud + click + 0.8f * deepClick;
            samples[i + 1] = samples[i + 1] * music + loud + 0.8f * click + deepClick;
            footsteps.addTo(samples[i], samples[i + 1]);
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
