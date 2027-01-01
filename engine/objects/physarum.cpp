#include "engine/objects/physarum.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>

namespace engine
{

Physarum::Physarum(int gridWidth, int gridHeight, const PhysarumRules& ownRules, std::uint32_t seed)
    : width(gridWidth),
      height(gridHeight),
      rules(ownRules),
      random(seed)
{
    const std::size_t cells = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    taken.assign(cells, 0);
    trails.assign(cells, 0.0f);
    rowSums.assign(cells, 0.0f);

    // Anywhere, but never two in the same place.
    std::vector<int> places(cells);
    std::iota(places.begin(), places.end(), 0);
    std::shuffle(places.begin(), places.end(), random);
    const auto count = static_cast<std::size_t>(std::clamp(rules.agents, 0.0f, 1.0f) * static_cast<float>(cells));
    if (rules.start != PhysarumStart::Everywhere)
    {
        // Those that are closest to the middle.
        const auto away = [this](int place)
        {
            const float x = std::abs(static_cast<float>(place % width) - 0.5f * static_cast<float>(width - 1));
            const float y = std::abs(static_cast<float>(place / width) - 0.5f * static_cast<float>(height - 1));
            return rules.start == PhysarumStart::Square ? std::max(x, y) : std::hypot(x, y);
        };
        std::sort(places.begin(), places.end(), [&](int one, int other) { return away(one) < away(other); });
    }
    places.resize(count);
    agents.reserve(places.size());
    for (const int place : places)
    {
        taken[static_cast<std::size_t>(place)] = 1;
        agents.push_back({static_cast<float>(place % width), static_cast<float>(place / width), randomAngle()});
    }
}

float Physarum::randomAngle()
{
    return std::uniform_real_distribution<float>(0.0f, glm::two_pi<float>())(random);
}

int Physarum::cellAt(float x, float y) const
{
    const int column = static_cast<int>(std::floor(x + 0.5f));
    const int row = static_cast<int>(std::floor(y + 0.5f));
    return column < 0 || row < 0 || column >= width || row >= height ? -1 : row * width + column;
}

float Physarum::trailAt(float x, float y) const
{
    const int cell = cellAt(x, y);
    return cell < 0 ? 0.0f : trails[static_cast<std::size_t>(cell)];
}

void Physarum::move(Agent& agent)
{
    const float x = agent.x + rules.speed * std::cos(agent.angle);
    const float y = agent.y + rules.speed * std::sin(agent.angle);
    const int from = cellAt(agent.x, agent.y);
    const int to = cellAt(x, y);
    if (to != from)
    {
        if (to < 0 || taken[static_cast<std::size_t>(to)] != 0)
        {
            agent.angle = randomAngle();
            return;
        }
        taken[static_cast<std::size_t>(from)] = 0;
        taken[static_cast<std::size_t>(to)] = 1;
        trails[static_cast<std::size_t>(to)] += rules.deposit;
    }
    agent.x = x;
    agent.y = y;
}

void Physarum::sense(Agent& agent)
{
    const auto smell = [&](float turned)
    {
        return trailAt(agent.x + rules.sensorReach * std::cos(agent.angle + turned), agent.y + rules.sensorReach * std::sin(agent.angle + turned));
    };
    const float aside = glm::radians(rules.sensorAngle);
    const float ahead = smell(0.0f);
    const float right = smell(-aside);
    const float left = smell(aside);
    if (ahead > right && ahead > left)
    {
        return;
    }
    const float turn = glm::radians(rules.turn);
    if (ahead < right && ahead < left)
    {
        agent.angle += (random() & 1u) != 0 ? turn : -turn;
    }
    else if (right != left)
    {
        agent.angle += left > right ? turn : -turn;
    }
}

// Each cell becomes the average of itself and the eight around it, and fades. First along the rows,
// then across them.
void Physarum::spread()
{
    for (int y = 0; y < height; ++y)
    {
        const float* from = &trails[static_cast<std::size_t>(y) * static_cast<std::size_t>(width)];
        float* to = &rowSums[static_cast<std::size_t>(y) * static_cast<std::size_t>(width)];
        for (int x = 1; x < width - 1; ++x)
        {
            to[x] = from[x - 1] + from[x] + from[x + 1];
        }
        to[0] = from[0] + 2.0f * from[1];  // the edges are mirrors
        to[width - 1] = from[width - 1] + 2.0f * from[width - 2];
    }
    const float kept = (1.0f - rules.fade) / 9.0f;
    for (int y = 0; y < height; ++y)
    {
        const auto row = [&](int number)
        {
            return &rowSums[static_cast<std::size_t>(number) * static_cast<std::size_t>(width)];
        };
        const float* below = row(y > 0 ? y - 1 : 1);
        const float* here = row(y);
        const float* above = row(y < height - 1 ? y + 1 : height - 2);
        float* to = &trails[static_cast<std::size_t>(y) * static_cast<std::size_t>(width)];
        for (int x = 0; x < width; ++x)
        {
            to[x] = std::max(kept * (below[x] + here[x] + above[x]) - rules.loss, 0.0f);
        }
    }
}

void Physarum::step()
{
    // In another order each time, as otherwise the first ones would always get the free cells.
    std::shuffle(agents.begin(), agents.end(), random);
    for (Agent& agent : agents)
    {
        move(agent);
    }
    for (Agent& agent : agents)
    {
        sense(agent);
    }
    spread();
}

const std::vector<float>& Physarum::trail() const
{
    return trails;
}

PhysarumGrowth::PhysarumGrowth(int gridWidth, int gridHeight)
    : width(gridWidth),
      height(gridHeight),
      thread([this]
             {
                 run();
             })
{
}

PhysarumGrowth::~PhysarumGrowth()
{
    {
        const std::lock_guard lock(mutex);
        ending = true;
    }
    changed.notify_all();
    thread.join();
}

void PhysarumGrowth::restart(const PhysarumRules& newRules)
{
    {
        const std::lock_guard lock(mutex);
        rules = newRules;
        restarting = true;
    }
    changed.notify_all();
}

void PhysarumGrowth::pause(bool wanted)
{
    {
        const std::lock_guard lock(mutex);
        paused = wanted;
    }
    changed.notify_all();
}

bool PhysarumGrowth::takePicture(std::vector<std::uint8_t>& picture)
{
    const std::lock_guard lock(mutex);
    if (!fresh)
    {
        return false;
    }
    std::swap(picture, newest);
    fresh = false;
    return true;
}

int PhysarumGrowth::age() const
{
    return steps;
}

void PhysarumGrowth::run()
{
    using Clock = std::chrono::steady_clock;
    const auto stepTime = std::chrono::milliseconds(33);
    std::random_device seeds;
    PhysarumRules nothing;
    nothing.agents = 0.0f;
    Physarum physarum(width, height, nothing, 0);  // an empty one, until we know the rules
    Clock::time_point next = Clock::now();
    while (true)
    {
        {
            std::unique_lock lock(mutex);
            changed.wait(lock, [this]
                         {
                             return ending || restarting || !paused;
                         });
            if (ending)
            {
                return;
            }
            if (restarting)
            {
                restarting = false;
                const PhysarumRules chosen = rules;
                lock.unlock();
                physarum = Physarum(width, height, chosen, seeds());
                smooth.assign(physarum.trail().size(), 0.0f);
                brightest = 0.0f;
                steps = 0;
            }
        }
        physarum.step();
        paint(physarum.trail());
        ++steps;
        {
            const std::lock_guard lock(mutex);
            std::swap(newest, canvas);
            fresh = true;
        }

        // If a step took too long we do not try to catch up.
        next = std::max(next + stepTime, Clock::now());
        std::this_thread::sleep_until(next);
    }
}

void PhysarumGrowth::paint(const std::vector<float>& trail)
{
    float highest = 0.0f;
    for (std::size_t i = 0; i < trail.size(); ++i)
    {
        smooth[i] += 0.25f * (trail[i] - smooth[i]);
        highest = std::max(highest, smooth[i]);
    }

    // The strongest trail is white, whatever the rules are. This follows slowly, so that the
    // picture does not flicker.
    brightest = brightest > 0.0f ? brightest + 0.05f * (highest - brightest) : highest;
    const float scale = 255.0f / std::max(0.8f * brightest, 1e-4f);
    canvas.resize(smooth.size());
    for (std::size_t i = 0; i < smooth.size(); ++i)
    {
        canvas[i] = static_cast<std::uint8_t>(std::min(scale * smooth[i], 255.0f));
    }
}

} // namespace engine
