#pragma once

#include "engine/core/gl.hpp"

#include <string>
#include <vector>

namespace engine
{

enum class Look;

// Compiles and links a vertex + fragment shader pair from the shader folder.
// Either may be split over several files, which are joined in order. The constants
// "simpleLook", "inDesert", "ugly", "jungle", "lab" and "dark" tell the shaders which look they are compiled for.
// What the vertex shader writes to the variables in "kept" can be caught in a buffer, one after the other.
// Throws std::runtime_error with the driver's log if anything fails.
GLuint loadProgram(const std::vector<std::string>& vertexFiles,
                   const std::vector<std::string>& fragmentFiles, Look look,
                   const std::vector<const char*>& kept = {});

// Where the shaders are. By default that is the engine's source folder; a program that is
// moved to another computer must bring them along and say where. Call this first.
void setShaderFolder(const std::string& folder);

} // namespace engine
