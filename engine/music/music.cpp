#include "engine/music/music.hpp"

#include "engine/music/camera_sound.hpp"
#include "engine/music/group_snap.hpp"
#include "engine/music/lab_room.hpp"
#include "engine/music/snap_echo.hpp"

#include <dlfcn.h>

#include <algorithm>
#include <array>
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

// Everything together, so that nobody has to turn the computer down for us.
static const float masterLoudness = 0.22f;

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

// An old mirror camera takes a photo, see camera_sound.hpp.
class Shutter
{
public:
    Shutter()
        : sound(makeCameraSound())
    {
        for (float& value : sound)
        {
            // The last clack is much louder than the rest. This brings them closer together.
            value = 0.5f * std::tanh(1.8f * value);
        }
        sample = sound.size();
    }

    void start(float volume)
    {
        loudness = volume;
        sample = 0;
    }

    float next()
    {
        return sample < sound.size() ? loudness * sound[sample++] : 0.0f;
    }

private:
    std::vector<float> sound;
    std::size_t sample = 0;
    float loudness = 0.0f;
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

// The small beep of an old computer: two soft notes, upwards when it comes on and downwards when
// it goes off.
class Beep
{
public:
    void start(bool on, float volume)
    {
        goesUp = on;
        loudness = volume;
        sample = 0;
        turn = 0.0f;
    }

    float next()
    {
        const float rate = static_cast<float>(MusicSynth::sampleRate);
        const float seconds = static_cast<float>(sample) / rate;
        const float noteLength = 0.085f;
        if (loudness <= 0.0f || seconds > 2.0f * noteLength + 0.15f)
        {
            return 0.0f;
        }
        ++sample;
        const bool second = seconds >= noteLength;
        turn += 6.2832f * (second == goesUp ? 659.3f : 440.0f) / rate;
        turn -= turn > 6.2832f ? 6.2832f : 0.0f;

        // The first note stops short, and the second one fades.
        const float since = second ? seconds - noteLength : seconds;
        const float end = second ? std::exp(-since / 0.05f) * std::min((noteLength + 0.15f - since) / 0.02f, 1.0f) : std::min((noteLength - since) / 0.012f, 1.0f);
        return 0.30f * loudness * std::min(since / 0.006f, 1.0f) * end * (std::sin(turn) + 0.18f * std::sin(3.0f * turn));
    }

private:
    bool goesUp = false;
    float loudness = 0.0f;
    float turn = 0.0f;
    int sample = 0;
};

// Plays what it hears at another speed, so it falls behind.
class Tape
{
public:
    explicit Tape(double seconds)
        : samples(static_cast<std::size_t>(seconds * MusicSynth::sampleRate) + 2)
    {
    }

    void rewind()
    {
        length = 0;
        place = 0.0;
        speed = 1.0;
    }

    // It takes a moment to reach the speed: 1 is as it should be, and below 0 it goes backwards.
    void play(double wantedSpeed, float& one, float& other)
    {
        samples[std::min(length, samples.size() - 1)] = {one, other};
        ++length;
        const std::size_t last = std::min(length, samples.size()) - 1;
        speed += (wantedSpeed - speed) / (0.018 * static_cast<double>(MusicSynth::sampleRate));
        place = std::clamp(place + speed, 0.0, static_cast<double>(last));
        const std::size_t before = static_cast<std::size_t>(place);
        const std::size_t after = std::min(before + 1, last);
        const float part = static_cast<float>(place - static_cast<double>(before));
        one = samples[before][0] + part * (samples[after][0] - samples[before][0]);
        other = samples[before][1] + part * (samples[after][1] - samples[before][1]);
    }

private:
    std::vector<std::array<float, 2>> samples;
    std::size_t length = 0;
    double place = 0.0;  // in samples
    double speed = 1.0;
};

// The power of the lab runs out: everything gets slower and deeper, and then a relay lets go.
class WindDown
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        tape.rewind();
    }

    void addTo(float& one, float& other)
    {
        const double seconds = static_cast<double>(sample) / static_cast<double>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > Music::timeToStop + 0.6)
        {
            loudness = 0.0f;
            return;
        }
        ++sample;
        float crackle = 0.0f;
        for (const double spark : {0.0, 0.021, 0.055, 0.34, 0.352, 0.391, 0.47, 1.02})
        {
            crackle += seconds < spark + 0.05 ? 0.42f * knock(random, static_cast<float>(seconds - spark), 420.0f) : 0.0f;
        }
        if (seconds >= Music::timeToStop)
        {
            one = other = 0.5f * loudness * knock(random, static_cast<float>(seconds - Music::timeToStop), 75.0f);
            return;
        }
        const double left = 1.0 - seconds / Music::timeToStop;
        const double speed = std::pow(left, 1.2) * (1.0 + 0.06 * std::sin(6.283185307 * 2.1 * seconds));
        tape.play(speed, one, other);
        const float fading = static_cast<float>(std::min(left / 0.12, 1.0));  // so that it does not stop with a click
        one = fading * one + loudness * crackle;
        other = fading * other + 0.8f * loudness * crackle;
    }

private:
    std::minstd_rand random;
    Tape tape{Music::timeToStop};
    float loudness = 0.0f;
    int sample = 0;
};

// Bzzzt, and again bzzzt, and then the tube goes out. The music goes wrong with it, like a tape
// that loses its power: it drags and wobbles, comes back out of tune, is pulled backwards for a
// moment, and then winds down until it stands still.
class Breakdown
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        turn = 0.0;
        buzz = 0.0f;
        tape.rewind();
    }

    void addTo(float& one, float& other)
    {
        if (loudness <= 0.0f)
        {
            return;
        }
        const float rate = static_cast<float>(MusicSynth::sampleRate);
        const double seconds = static_cast<double>(sample) / static_cast<double>(MusicSynth::sampleRate);
        ++sample;
        if (seconds > Music::timeToCut + 0.6)
        {
            loudness = 0.0f;
            return;
        }
        float own = 0.4f * knock(random, static_cast<float>(seconds), 260.0f);  // the key
        if (seconds < Music::timeToCut)
        {
            tape.play(speedAt(seconds), one, other);
            const bool buzzes = (seconds > Music::firstBuzz && seconds < Music::firstBuzzEnd) || seconds > Music::secondBuzz;
            buzz = std::clamp(buzz + (buzzes ? 1.0f : -1.0f) / (0.008f * rate), 0.0f, 1.0f);
            own += buzz > 0.0f ? buzz * hum(rate) : 0.0f;
        }
        else
        {
            // A clunk, and a faint whistle that falls as the picture shrinks.
            const float after = static_cast<float>(seconds - Music::timeToCut);
            one = other = 0.0f;
            turn += 6.283185307 * static_cast<double>(300.0f + 3200.0f * std::exp(-9.0f * after)) / static_cast<double>(rate);
            own += 0.8f * knock(random, after, 75.0f) + 0.03f * std::min(after / 0.005f, 1.0f) * std::exp(-7.0f * after) * static_cast<float>(std::sin(turn));
        }
        one += loudness * own;
        other += loudness * own;
    }

private:
    // How fast the music runs: 1 is as it should be, and below 0 it goes backwards.
    static double speedAt(double seconds)
    {
        if (seconds < Music::firstBuzz)
        {
            return 1.0;
        }
        if (seconds < Music::firstBuzzEnd)
        {
            return 0.50 + 0.22 * std::sin(6.283185307 * 8.0 * (seconds - Music::firstBuzz));
        }
        if (seconds < Music::secondBuzz)
        {
            return 0.84 + 0.13 * std::sin(6.283185307 * 4.5 * (seconds - Music::firstBuzzEnd));
        }
        const double backwards = 0.10;  // seconds
        const double since = seconds - Music::secondBuzz - backwards;
        return since < 0.0 ? -1.1 : 0.85 * std::max(1.0 - since / (Music::timeToCut - Music::secondBuzz - backwards), 0.0);
    }

    // Electricity where it should not be, like a loose contact.
    float hum(float rate)
    {
        turn += 6.283185307 * 100.0 / static_cast<double>(rate);
        float sum = 0.0f;
        for (const int part : {1, 2, 3, 5, 8, 12})
        {
            sum += static_cast<float>(std::sin(static_cast<double>(part) * turn)) / std::sqrt(static_cast<float>(part));
        }
        const float trembling = 0.75f + 0.25f * static_cast<float>(std::sin(0.23 * turn));
        return 0.09f * trembling * sum;
    }

    std::minstd_rand random;
    Tape tape{Music::timeToCut};
    float buzz = 0.0f;  // from 0 to 1
    float loudness = 0.0f;
    double turn = 0.0;
    int sample = 0;
};

// Thick cloth: a dull rustle that swells and fades in a few uneven folds.
class Cloth
{
public:
    void start(float volume, float newLength)
    {
        loudness = volume;
        length = newLength;
        sample = 0;
        for (float& fold : folds)
        {
            fold = std::uniform_real_distribution<float>(0.0f, 0.75f)(random);
        }
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > length)
        {
            return 0.0f;
        }
        ++sample;
        const float part = seconds / length;
        float moving = 0.25f;
        for (const float fold : folds)
        {
            const float since = (part - fold) / 0.11f;
            moving += std::exp(-since * since);
        }
        const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
        high[0] += 0.13f * (noise - high[0]);
        high[1] += 0.13f * (high[0] - high[1]);
        low += 0.022f * (high[1] - low);
        return loudness * 0.36f * moving * std::sin(3.14159f * part) * (high[1] - low);
    }

private:
    std::minstd_rand random;
    std::array<float, 4> folds = {};  // when they move, as parts of the whole
    float loudness = 0.0f;
    float length = 1.0f;
    float high[2] = {};
    float low = 0.0f;
    int sample = 0;
};

// Our weight in a soft seat: a dull thump, and a spring that gives way.
class Seat
{
public:
    void start(float volume)
    {
        loudness = volume;
        sample = 0;
        turn = 0.0;
        cover.start(0.8f * volume, 0.45f);
    }

    float next()
    {
        const float seconds = static_cast<float>(sample) / static_cast<float>(MusicSynth::sampleRate);
        if (loudness <= 0.0f || seconds > 0.6f)
        {
            return 0.0f;
        }
        ++sample;
        const float thump = std::sin(6.2832f * 62.0f * seconds) * std::min(seconds / 0.015f, 1.0f) * std::exp(-seconds / 0.07f);
        const float since = std::max(seconds - 0.10f, 0.0f);
        turn += 6.283185307 * static_cast<double>(210.0f - 70.0f * since / 0.5f) / static_cast<double>(MusicSynth::sampleRate);
        const float spring = static_cast<float>(std::sin(turn + 1.2 * std::sin(0.13 * turn))) * std::min(since / 0.03f, 1.0f) * std::exp(-since / 0.10f);
        return cover.next() + loudness * (0.30f * thump + 0.022f * spring);
    }

private:
    Cloth cover;
    float loudness = 0.0f;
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

void Music::playBreakdown(float volume)
{
    wantedBreakdown = volume;
}

void Music::playWindDown(float volume)
{
    wantedWindDown = volume;
}

void Music::playShutter(float volume)
{
    wantedShutter = volume;
}

void Music::playSwitch(float volume)
{
    wantedSwitch = volume;
}

void Music::playCloth(float volume)
{
    wantedCloth = volume;
}

void Music::playSeat(float volume)
{
    wantedSeat = volume;
}

void Music::playPowerCut(float volume)
{
    wantedPowerCut = volume;
}

void Music::playBeep(bool on, float volume)
{
    beepsUp = on;
    wantedBeep = volume;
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

void Music::hush(bool quiet)
{
    hushed = quiet;
}

void Music::playGroupSnap(int stage, float volume)
{
    wantedStage = stage;
    wantedGroupSnap = volume;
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
// the music of the moon is softer than the others. The fan in the lab is meant to stay a bit quieter.
static float loudnessOf(Mood mood)
{
    switch (mood)
    {
    case Mood::Room:
        return 2.14f;
    case Mood::Deep:
        return 1.23f;
    case Mood::Rainy:
        return 0.58f;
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
    Breakdown breakdown;
    WindDown windDown;
    Switch lightSwitch;
    Shutter shutter;
    PowerCut powerCut;
    Cloth cloth;
    Seat seat;
    Beep beep;
    Footsteps footsteps(std::random_device{}());
    Keyboard keyboard(std::random_device{}());
    GroupSnap groupSnap;
    SnapEcho snapEcho;
    float heardShare = 1.0f;  // of the music, see hush()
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
        const float breaking = wantedBreakdown.exchange(0.0f);
        if (breaking > 0.0f)
        {
            breakdown.start(breaking);
        }
        const float slowing = wantedWindDown.exchange(0.0f);
        if (slowing > 0.0f)
        {
            windDown.start(slowing);
        }
        const float beeping = wantedBeep.exchange(0.0f);
        if (beeping > 0.0f)
        {
            beep.start(beepsUp, beeping);
        }
        const float rustling = wantedCloth.exchange(0.0f);
        if (rustling > 0.0f)
        {
            cloth.start(rustling, 0.8f);
        }
        const float sitting = wantedSeat.exchange(0.0f);
        if (sitting > 0.0f)
        {
            seat.start(sitting);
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
        const float together = wantedGroupSnap.exchange(0.0f);
        if (together > 0.0f)
        {
            groupSnap.start(wantedStage, together);
            snapEcho.start(wantedStage, together);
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
            if (volume < 0.002f)
            {
                roomShare = roomGoal;  // nobody hears it jump
                musicLoudness = musicGoal;
            }
            for (std::size_t ear = 0; ear < 2; ++ear)
            {
                samples[i + ear] = (1.0f - roomShare) * musicLoudness * samples[i + ear] + roomShare * loudnessOf(Mood::Room) * roomSamples[i + ear];
            }
            const float loud = lightSwitch.next() + shutter.next() + beep.next() + powerCut.next() + cloth.next() + seat.next() + keyboard.next();
            const float goingDown = 1.0f / (0.03f * static_cast<float>(MusicSynth::sampleRate));
            const float comingBack = 1.0f / (2.0f * static_cast<float>(MusicSynth::sampleRate));
            heardShare = std::clamp(heardShare + (hushed ? -goingDown : comingBack), 0.0f, 1.0f);
            const float music = volume * heardShare * heardShare;
            samples[i] *= music;
            samples[i + 1] *= music;
            breakdown.addTo(samples[i], samples[i + 1]);
            windDown.addTo(samples[i], samples[i + 1]);
            const float click = snap.next();          // the left hand
            const float deepClick = deepSnap.next();  // the right one
            samples[i] += loud + click + 0.8f * deepClick;
            samples[i + 1] += loud + 0.8f * click + deepClick;
            footsteps.addTo(samples[i], samples[i + 1]);
            float left = 0.0f;
            float right = 0.0f;
            groupSnap.next(left, right);
            samples[i] += left;
            samples[i + 1] += right;
            snapEcho.addTo(samples[i], samples[i + 1], left + right);
            samples[i] *= masterLoudness;
            samples[i + 1] *= masterLoudness;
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
