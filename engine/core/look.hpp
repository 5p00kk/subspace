#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/space.hpp"

#include <array>
#include <string>
#include <vector>

namespace engine
{

enum class Look
{
    Simple,  // plain colours and lines
    Pretty,  // desert, trees and sunlight
    Ugly,    // ash, mist, dead trees and a blood moon
    Jungle,  // moss, rocks and gray rain mist
    Lab,     // a closed white room with a planter in the middle
    Dark,    // night, where only mold gives light
    Cave,    // the evening sun falls through a hole in the roof
    Moon     // gray craters under a black sky, with a planet of mold and an eclipse that never ends
};
constexpr int lookCount = 8;

// The lab and the dark: small places for a single plant. They have a level floor and light
// from above.
constexpr bool isRoom(Look look)
{
    return look == Look::Lab || look == Look::Dark;
}

// The lab, the cave and the moon also exist in hyperbolic space, but the dark only in flat space.
constexpr bool existsIn(Look look, Space space)
{
    return (!isRoom(look) && look != Look::Cave && look != Look::Moon) || space == Space::Flat || (look != Look::Dark && space == Space::Hyperbolic);
}

// These look like an old film: grain that keeps moving, and dark corners.
constexpr bool hasFilm(Look look)
{
    return look == Look::Ugly || look == Look::Jungle || look == Look::Cave || look == Look::Moon;
}

// A shader program that is compiled separately for each look, so that no time is lost
// on what the look does not need. Each one is made when it is first used.
class LookProgram
{
public:
    // The files are joined in order, see shader.hpp.
    LookProgram(std::vector<std::string> vertexFiles, std::vector<std::string> fragmentFiles);
    ~LookProgram();
    LookProgram(const LookProgram&) = delete;
    LookProgram& operator=(const LookProgram&) = delete;

    // Selects the program for a look and returns it.
    GLuint use(Look look);

private:
    std::vector<std::string> vertexNames;
    std::vector<std::string> fragmentNames;
    std::array<GLuint, lookCount> programs{};
};

} // namespace engine
