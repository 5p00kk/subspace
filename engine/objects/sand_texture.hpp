#pragma once

#include <cstdint>
#include <vector>

namespace engine
{

// A square picture that repeats without visible seams. Per pixel: the surface's
// tilt along x and z (128 is level), a colour variation and the height.
struct SandTexture
{
    int size = 0;
    std::vector<std::uint8_t> pixels;  // RGBA
};

SandTexture makeSandRipples();  // wind ripples, for an area of 12 x 12 units
SandTexture makeSandGrains();   // single grains, for an area of 1.5 x 1.5 units

} // namespace engine
