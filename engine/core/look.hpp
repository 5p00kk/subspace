#pragma once

#include "engine/core/gl.hpp"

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
    Lab,     // a closed white room with a planter in the middle; only in flat space
    Dark     // night on a level floor, where only mold gives light; only in flat space
};
constexpr int lookCount = 6;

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
