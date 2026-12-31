#include "engine/core/look.hpp"

#include "engine/core/shader.hpp"

#include <cmath>
#include <utility>

namespace engine
{

LookProgram::LookProgram(std::vector<std::string> vertexFiles, std::vector<std::string> fragmentFiles)
    : vertexNames(std::move(vertexFiles)),
      fragmentNames(std::move(fragmentFiles))
{
}

LookProgram::~LookProgram()
{
    for (const GLuint program : programs)
    {
        glDeleteProgram(program);  // ignores those that were never made
    }
}

GLuint LookProgram::use(Look look)
{
    GLuint& program = programs[static_cast<std::size_t>(look)];
    if (program == 0)
    {
        program = loadProgram(vertexNames, fragmentNames, look);
    }
    glUseProgram(program);

    // Clouds and film grain keep moving. Start over every few hours, before precision runs out.
    glUniform1f(glGetUniformLocation(program, "lookTime"),
                static_cast<float>(std::fmod(glfwGetTime(), 10000.0)));
    return program;
}

} // namespace engine
