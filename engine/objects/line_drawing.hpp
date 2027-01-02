#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// Anything drawn with nothing but thin lines and round dots, for the glitch look.
struct Line
{
    glm::vec4 from;  // w is 1, except for what is in the coordinates of hyperbolic space already
    glm::vec4 to;
    float light = 1.0f;   // from 0, black, to 1, white
    float radius = 0.0f;  // units; what is thinner than the thinnest line is drawn like that one
};

struct Dot
{
    glm::vec3 place;
    float radius;  // units
};

struct LineDrawing
{
    std::vector<Line> lines;
    std::vector<Dot> dots;
    float boldness = 1.0f;  // how wide the thinnest lines are, compared to the usual ones
};

} // namespace engine
