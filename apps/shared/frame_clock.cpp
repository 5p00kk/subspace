#include "shared/frame_clock.hpp"

#include <algorithm>
#include <cmath>

FrameClock::FrameClock(double now)
    : last(now)
{
}

double FrameClock::step(double now)
{
    const double longest = 0.1;
    const double real = now - last;
    last = now;
    if (real >= longest)
    {
        owed = 0.0;
        return longest;
    }
    if (std::abs(real - period) < 0.25 * period)
    {
        period += 0.02 * (real - period);
    }

    // A picture that came late was missed once or more. If it does not fit at all, there is no rhythm to keep.
    const double count = std::round(real / period);
    const bool fits = count >= 1.0 && std::abs(real - count * period) < 0.35 * period;
    double step = fits ? count * period : real;

    // Catch up so slowly that nobody sees it.
    owed += real - step;
    const double most = 0.01 * period;
    const double part = std::clamp(0.05 * owed, -most, most);
    owed -= part;
    step += part;
    return std::clamp(step, 0.0, longest);
}
