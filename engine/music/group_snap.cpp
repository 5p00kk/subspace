#include "engine/music/group_snap.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

static const float rate = static_cast<float>(GroupSnap::sampleRate);
static const double twoPi = 6.283185307;

GroupSnap::GroupSnap()
{
    const std::size_t lengths[] = {1153, 1399, 1789, 2111};  // samples, without common divisors
    for (std::size_t i = 0; i < ways; ++i)
    {
        room[i].assign(lengths[i], 0.0f);
    }
}

void GroupSnap::start(int stage, float volume)
{
    const std::size_t sizes[] = {4, 8, most};
    const float loosest[] = {0.014f, 0.022f, 0.030f};  // seconds between the first and the last one
    const float tails[] = {0.30f, 0.42f, 0.55f};
    const std::size_t index = static_cast<std::size_t>(std::clamp(stage, 1, 3) - 1);
    count = sizes[index];
    tail = tails[index];
    loudness = volume;
    time = 0.0f;

    const auto between = [this](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    for (std::size_t i = 0; i < count; ++i)
    {
        // The first two are ours, close and strong. The others stand around us.
        const bool ours = i < 2;
        Person person;
        person.when = ours ? 0.004f * static_cast<float>(i) : loosest[index] * std::pow(between(0.0f, 1.0f), 0.8f);
        person.side = ours ? (i == 0 ? -0.35f : 0.35f) : between(-1.0f, 1.0f);
        person.pitch = ours ? (i == 0 ? 1380.0f : 1130.0f) : between(980.0f, 2050.0f);
        person.strength = ours ? 0.62f : between(0.20f, 0.42f);
        people[i] = person;
    }
}

// The finger leaves the thumb with a faint tick, and slaps onto the palm a moment later. The hollow
// under it gives the slap its note, which drops a little.
float GroupSnap::snapOf(Person& person, float since)
{
    if (since < 0.0f || since > 0.20f)
    {
        return 0.0f;
    }
    const float noise = std::uniform_real_distribution<float>(-1.0f, 1.0f)(random);
    person.smooth += 0.55f * (noise - person.smooth);
    person.smoother += 0.10f * (person.smooth - person.smoother);
    const float crisp = person.smooth - person.smoother;
    const float tick = 0.22f * crisp * std::exp(-since / 0.0016f);

    const float slap = since - 0.007f;
    if (slap < 0.0f)
    {
        return person.strength * tick;
    }
    const float rise = std::min(slap / 0.0004f, 1.0f);
    const float drop = 1.0f + 0.35f * std::exp(-slap / 0.006f);
    person.phase += static_cast<double>(person.pitch * drop / rate);
    person.bodyPhase += static_cast<double>(0.37f * person.pitch * drop / rate);
    const float crack = 1.5f * crisp * std::exp(-slap / 0.0045f) + 0.30f * crisp * std::exp(-slap / 0.022f);
    const float hollow = 0.85f * static_cast<float>(std::sin(twoPi * person.phase)) * std::exp(-slap / 0.011f) +
                         0.25f * static_cast<float>(std::sin(twoPi * 2.31 * person.phase)) * std::exp(-slap / 0.005f);
    const float body = 0.45f * static_cast<float>(std::sin(twoPi * person.bodyPhase)) * std::exp(-slap / 0.018f);
    return person.strength * (tick + rise * (crack + hollow + body));
}

void GroupSnap::next(float& left, float& right)
{
    left = right = 0.0f;
    if (time > 1.5f)
    {
        return;
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        Person& person = people[i];
        const float sound = snapOf(person, time - person.when);
        left += sound * std::sqrt(0.5f * (1.0f - 0.9f * person.side));
        right += sound * std::sqrt(0.5f * (1.0f + 0.9f * person.side));
    }

    std::array<float, ways> heard;
    float sum = 0.0f;
    for (std::size_t i = 0; i < ways; ++i)
    {
        dull[i] += 0.50f * (room[i][position[i]] - dull[i]);
        heard[i] = dull[i];
        sum += heard[i];
    }
    for (std::size_t i = 0; i < ways; ++i)
    {
        room[i][position[i]] = (i % 2 == 0 ? left : right) + 0.74f * (heard[i] - 0.5f * sum);
        position[i] = (position[i] + 1) % room[i].size();
    }

    // Many hands together must not get too loud for the speakers.
    const auto press = [this](float value)
    {
        return loudness * 1.25f * std::tanh(0.95f * value);
    };
    left = press(left + tail * (heard[0] - heard[2]));
    right = press(right + tail * (heard[1] - heard[3]));
    time += 1.0f / rate;
}

} // namespace engine
