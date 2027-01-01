#include "engine/music/snap_echo.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

static const float twoPi = 6.2832f;
static const float rate = static_cast<float>(SnapEcho::sampleRate);

static float smooth(float x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

namespace
{

// How each of the three echoes sounds.
struct Stage
{
    float echo;    // how loud the snap comes back
    float drive;   // how badly it is overloaded
    float wobble;  // how unsteady its pitch is, in seconds of delay
    float slower;  // 0.2 plays it a fifth slower, and lower
    float thump;   // how hard it hits
    float deep;    // how low the thump ends, in Hz
    float length;  // and how long it takes, in seconds
};

const Stage stages[] = {
    {0.55f, 2.0f, 0.0004f, 0.10f, 0.00f, 50.0f, 0.10f},
    {0.80f, 5.0f, 0.0010f, 0.25f, 0.50f, 44.0f, 0.22f},
    {0.90f, 12.0f, 0.0024f, 0.45f, 0.75f, 35.0f, 0.45f},
};

} // namespace

SnapEcho::SnapEcho()
    : tape(sampleRate, 0.0f)
{
}

void SnapEcho::start(int newStage, float volume)
{
    stage = std::clamp(newStage, 1, 3);
    loudness = volume;
    time = 0.0f;
    thumpPhase = 0.0;
}

// What was on the tape this many seconds ago.
float SnapEcho::played(float delay) const
{
    const float back = std::clamp(delay, 0.0f, 0.95f) * rate;
    const std::size_t whole = static_cast<std::size_t>(back);
    const float a = tape[(position + tape.size() - whole) % tape.size()];
    const float b = tape[(position + tape.size() - whole - 1) % tape.size()];
    return a + (back - static_cast<float>(whole)) * (b - a);
}

// Like a fist on a big door: it starts higher and drops at once.
float SnapEcho::thump(float since)
{
    const Stage& now = stages[stage - 1];
    thumpPhase += static_cast<double>((now.deep + 115.0f * std::exp(-since / 0.022f) + 25.0f * std::exp(-since / 0.09f)) / rate);
    const float body = std::tanh(2.8f * static_cast<float>(std::sin(6.283185307 * thumpPhase)));
    return now.thump * body * std::min(since / 0.003f, 1.0f) * std::exp(-since / now.length);
}

// The room that bends, lower and lower.
float SnapEcho::groan(float since)
{
    const float share = std::min(since / 2.0f, 1.0f);
    const float pitch = 92.0f * std::pow(2.0f, -1.2f * smooth(share));
    float sum = 0.0f;
    const float tuning[3] = {1.0f, 1.007f, 1.502f};
    for (int i = 0; i < 3; ++i)
    {
        groanPhase[i] += static_cast<double>(pitch * tuning[i] / rate);
        groanPhase[i] -= std::floor(groanPhase[i]);
        sum += static_cast<float>(2.0 * groanPhase[i] - 1.0);
    }
    const float shape = smooth(since / 0.9f) * (1.0f - smooth((share - 0.72f) / 0.28f));
    const float opening = 1.0f - std::exp(-twoPi * (140.0f + 520.0f * shape) / rate);
    groanState[0] += opening * (std::tanh(1.5f * sum) - groanState[0]);
    groanState[1] += opening * (groanState[0] - groanState[1]);
    return 0.22f * shape * groanState[1];
}

void SnapEcho::addTo(float& left, float& right, float snap)
{
    if (stage == 0 || time > 4.0f)
    {
        return;
    }
    const Stage& now = stages[stage - 1];
    tape[position] = std::tanh(now.drive * snap) / std::pow(now.drive, 0.72f);

    const float since = time - timeToEcho;
    if (since >= 0.0f)
    {
        // Reading ever farther back plays it slower. The ears do not quite agree on how much.
        const float gone = 1.0f - smooth((since - 0.45f) / 0.15f);
        float heard[2];
        for (int ear = 0; ear < 2; ++ear)
        {
            const float wobble = now.wobble * (1.0f - std::cos(twoPi * (ear == 0 ? 5.3f : 6.7f) * since));
            const float value = gone > 0.0f ? gone * now.echo * played(timeToEcho + now.slower * since + wobble) : 0.0f;
            dull[ear] += 0.42f * (value - dull[ear]);
            rumble[ear] += 0.006f * (dull[ear] - rumble[ear]);
            heard[ear] = dull[ear] - rumble[ear];
        }
        const float deep = loudness * (thump(since) + (stage == 3 ? groan(since) : 0.0f));
        left += heard[0] + deep;
        right += heard[1] + deep;
    }
    position = (position + 1) % tape.size();
    time += 1.0f / rate;
}

} // namespace engine
