#include "engine/core/whirlpool.hpp"

#include <cmath>

namespace engine
{

float fastestWind(const Whirlpool& whirlpool)
{
    return std::hypot(whirlpool.swirl, whirlpool.pull);
}

OneWayRing findOneWayRing(const Whirlpool& whirlpool)
{
    // Solve  pull * 2 * core * r / (r^2 + core^2) = 1  for r.
    const float pull = std::abs(whirlpool.pull);
    if (pull <= 1.0f)
    {
        return {};
    }
    const float spread = std::sqrt(pull * pull - 1.0f);
    return {whirlpool.core * (pull - spread), whirlpool.core * (pull + spread)};
}

} // namespace engine
