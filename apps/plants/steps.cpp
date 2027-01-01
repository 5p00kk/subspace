#include "steps.hpp"

#include <algorithm>
#include <cmath>

using namespace engine;

void Steps::update(const Motion& motion, double seconds, Ground ground, Music& music, float volume)
{
    const double halfTurn = 3.14159265358979;
    double change = motion.stride - lastStride;
    change += change < 0.0 ? 2.0 * halfTurn : 0.0;
    lastStride = motion.stride;
    if (change > 0.5 * halfTurn)
    {
        change = 0.0;  // nobody walks that fast: we were put somewhere else, and start again
    }
    walked += change;
    const double ahead = seconds > 0.0 ? change / seconds * Music::delay : 0.0;
    const double count = std::floor((walked + ahead) / halfTurn - 0.5);

    // Both feet at once after a jump.
    const bool landed = motion.landing > 0.03f && lastLanding <= 0.03f;
    lastLanding = motion.landing;
    if (landed)
    {
        music.playStep(ground, 1.6f * volume);
    }
    else if (count > steps)
    {
        music.playStep(ground, volume);
    }
    steps = std::max(steps, count);
}
