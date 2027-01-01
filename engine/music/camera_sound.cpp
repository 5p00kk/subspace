#include "engine/music/camera_sound.hpp"

#include "engine/music/music_synth.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>

namespace engine
{

static const float rate = static_cast<float>(MusicSynth::sampleRate);

// How loud something is in each half octave from 566 Hz up, in decibels. Measured from a real camera: there
// is almost nothing below that.
constexpr int bandCount = 10;
using Bands = std::array<float, bandCount>;
static const Bands wheels = {-56.2f, -50.9f, -47.0f, -40.5f, -45.2f, -34.4f, -34.4f, -30.0f, -30.0f, -39.1f};
static const Bands lateWheels = {-65.6f, -52.6f, -42.3f, -44.7f, -39.4f, -34.2f, -32.2f, -30.9f, -25.3f, -27.1f};
static const Bands mirror = {-32.5f, -20.8f, -9.9f, -18.2f, -14.8f, -20.4f, -17.0f, -14.6f, -19.3f, -25.2f};
static const Bands clatter = {-32.2f, -24.2f, -20.4f, -19.2f, -21.9f, -14.5f, -18.5f, -17.3f, -18.0f, -23.5f};
static const Bands box = {-21.0f, -17.0f, -15.0f, -19.0f, -26.0f, -34.0f, -90.0f, -90.0f, -90.0f, -90.0f};  // of the camera, around the mirror

namespace
{

class Maker
{
public:
    Maker()
        : sound(static_cast<std::size_t>(1.25f * rate), 0.0f)
    {
    }

    std::vector<float> make()
    {
        // It is wound up, one tooth of a wheel after the other.
        tick(wheels, 0.0055f, 0.85f);
        tick(wheels, 0.0060f, 0.50f);
        run(wheels, 0.029f, 0.272f, 0.0074f, 0.0053f, 0.85f, 1.05f);

        // The mirror goes up: a short run, and then it lands in a few hits that come almost at once.
        run(lateWheels, mirrorGoesUp - 0.077f, mirrorGoesUp - 0.002f, 0.0097f, 0.0036f, 0.85f, 1.15f);
        const float landing[][2] = {{0.0f, 1.0f}, {0.0007f, 0.7f}, {0.0016f, 0.5f}, {0.0060f, 0.18f}, {0.0168f, 0.30f}, {0.0180f, 0.20f}, {0.0220f, 0.08f}, {0.0300f, 0.09f}};
        for (const auto& [later, strength] : landing)
        {
            clack(mirrorGoesUp + later, strength);
        }

        // And it falls down again, which is softer and more of a clatter. Some loose parts go on for a while.
        const float falling[][2] = {{-0.096f, 0.13f}, {-0.082f, 0.17f}, {-0.062f, 0.20f}, {-0.040f, 0.32f}, {-0.036f, 0.30f}, {-0.031f, 0.32f}, {-0.022f, 0.58f}, {-0.016f, 0.42f}, {-0.012f, 0.32f}, {-0.007f, 0.28f}, {-0.002f, 0.38f},
                                    {0.000f, 1.0f}, {0.0015f, 0.9f}, {0.006f, 0.75f}, {0.008f, 0.85f}, {0.012f, 0.45f}, {0.016f, 0.48f}, {0.025f, 0.22f}, {0.034f, 0.36f}, {0.036f, 0.20f}, {0.049f, 0.15f},
                                    {0.074f, 0.17f}, {0.078f, 0.12f}, {0.084f, 0.10f}, {0.098f, 0.08f}, {0.122f, 0.07f}, {0.130f, 0.22f}, {0.142f, 0.30f}, {0.159f, 0.14f}, {0.168f, 0.18f}, {0.177f, 0.10f}};
        for (const auto& [later, strength] : falling)
        {
            ring(clatter, mirrorFalls + later, strength, 0.0034f, 7, 0.90f);
            ring(box, mirrorFalls + later, 0.30f * strength, 0.0080f, 7, 0.50f);
        }
        return std::move(sound);
    }

private:
    float between(float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    }

    // Teeth from one time to another. The time between them shrinks.
    void run(const Bands& bands, float from, float until, float slow, float fast, float quiet, float loud)
    {
        for (float time = from; time < until;)
        {
            const float part = (time - from) / (until - from);
            tick(bands, time, mix(quiet, loud, part) * between(0.75f, 1.25f));
            time += mix(slow, fast, std::sqrt(part)) * between(0.90f, 1.10f);
        }
    }

    static float mix(float a, float b, float part)
    {
        return a + part * (b - a);
    }

    void tick(const Bands& bands, float time, float strength)
    {
        ring(bands, time, strength, 0.0026f, 4);
    }

    void clack(float time, float strength)
    {
        // Somewhat lower than the real one, and with more weight.
        ring(mirror, time, strength, 0.0050f, 9, 0.78f);
        ring(box, time, strength, 0.0100f, 7, 0.45f);
    }

    // Metal that was hit: many tones without any order, and the high ones fade first. Each hit is a
    // little different.
    void ring(const Bands& bands, float time, float strength, float fading, int tones, float pitch = 1.0f)
    {
        const auto first = static_cast<std::size_t>(time * rate);
        const auto length = static_cast<std::size_t>(16.0f * fading * rate);
        for (int band = 0; band < bandCount; ++band)
        {
            const float low = pitch * 566.0f * std::pow(2.0f, 0.5f * static_cast<float>(band));
            const float level = strength * std::pow(10.0f, bands[static_cast<std::size_t>(band)] / 20.0f) / std::sqrt(static_cast<float>(tones));
            const float own = fading * std::pow(1.0f + low / 9000.0f, -0.5f);
            for (int i = 0; i < tones; ++i)
            {
                const float turn = 6.2832f * low * std::pow(2.0f, between(0.0f, 0.5f)) / rate;
                const float start = between(0.0f, 6.2832f);
                const float loud = level * between(0.5f, 1.4f);
                for (std::size_t k = 0; k < length && first + k < sound.size(); ++k)
                {
                    const float since = static_cast<float>(k) / rate;
                    sound[first + k] += loud * std::min(since / 0.00012f, 1.0f) * (0.93f * std::exp(-since / own) + 0.07f * std::exp(-since / (4.0f * own))) * std::sin(start + turn * static_cast<float>(k));
                }
            }
        }
    }

    std::minstd_rand random{8};
    std::vector<float> sound;
};

} // namespace

std::vector<float> makeCameraSound()
{
    return Maker().make();
}

} // namespace engine
