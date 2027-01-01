// Random numbers for the agents of the slime mold, see physarum.cpp.

uniform int moment;  // another one each time

uint scramble(uint value)
{
    value = value * 747796405u + 2891336453u;
    value = ((value >> ((value >> 28u) + 4u)) ^ value) * 277803737u;
    return (value >> 22u) ^ value;
}

// What to begin with, for each pixel.
uint seedAt(ivec2 pixel)
{
    return scramble(uint(pixel.x) + scramble(uint(pixel.y) + scramble(uint(moment))));
}

// From 0 to 1. Changes the seed for the next one.
float random(inout uint seed)
{
    seed = scramble(seed);
    return float(seed >> 8u) / 16777216.0;
}
