#pragma once

namespace engine
{

// Wind that carries light along. It spins around the vertical axis through the
// origin and can also flow in towards it (positive pull) or out (negative pull).
//
// At distance r from the axis, both speeds follow the curve 2*core*r / (r^2 + core^2):
// zero in the middle, highest at r = core, then fading out as 1/r.
struct Whirlpool
{
    float swirl = 0.0f;  // highest spinning speed, where 1 is the speed of light
    float pull = 0.0f;   // highest inward speed, where 1 is the speed of light
    float core = 1.5f;   // units
};

// Between these two distances the wind flows in (or out) faster than light, so
// light can only cross that ring one way. Both are zero if there is no such ring.
struct OneWayRing
{
    float inner = 0.0f;
    float outer = 0.0f;
};

float fastestWind(const Whirlpool& whirlpool);
OneWayRing findOneWayRing(const Whirlpool& whirlpool);

} // namespace engine
