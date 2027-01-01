#include "engine/music/keyboard.hpp"

#include <cmath>

namespace engine
{

Keyboard::Keyboard(unsigned seed)
    : random(seed)
{
}

float Keyboard::between(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

void Keyboard::press(Key key, float volume)
{
    Press& next = presses[nextPress];
    nextPress = (nextPress + 1) % presses.size();
    next = Press();
    next.sample = 0;
    next.loudness = volume * between(0.75f, 1.0f) * (key == Key::Light ? 0.45f : 1.0f);
    next.pitch = key == Key::Wide ? between(170.0f, 200.0f) : between(270.0f, 360.0f);
    next.release = between(0.070f, 0.110f);
}

// Plastic that hits plastic, "since" seconds ago.
static float knock(float since, float pitch, float noise)
{
    if (since < 0.0f)
    {
        return 0.0f;
    }
    const float turn = 6.2832f * pitch * since;
    return 0.55f * std::sin(turn) * std::exp(-since / 0.014f) + 0.20f * std::sin(3.7f * turn) * std::exp(-since / 0.006f) + 0.60f * noise * std::exp(-since / 0.005f);
}

float Keyboard::next()
{
    float sum = 0.0f;
    for (Press& press : presses)
    {
        const float seconds = static_cast<float>(press.sample) / static_cast<float>(sampleRate);
        if (seconds > 0.2f)
        {
            continue;
        }
        ++press.sample;
        press.dull += 0.28f * (between(-1.0f, 1.0f) - press.dull);

        // The click comes first, halfway down.
        const float click = 0.16f * std::sin(6.2832f * 2300.0f * seconds) * std::exp(-seconds / 0.002f);
        sum += press.loudness * (click + knock(seconds - 0.008f, press.pitch, press.dull) + 0.30f * knock(seconds - press.release, 1.35f * press.pitch, press.dull));
    }
    return 0.55f * sum;
}

} // namespace engine
