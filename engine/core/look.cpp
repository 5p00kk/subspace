#include "engine/core/look.hpp"

#include "engine/core/shader.hpp"

#include <cmath>
#include <utility>

namespace engine
{

LookProgram::LookProgram(std::vector<std::string> vertexFiles, std::vector<std::string> fragmentFiles, std::vector<const char*> keptOutputs)
    : vertexNames(std::move(vertexFiles)),
      fragmentNames(std::move(fragmentFiles)),
      kept(std::move(keptOutputs))
{
}

LookProgram::~LookProgram()
{
    // Deleting a program that is still in use spoils the first picture of the next one.
    glUseProgram(0);
    for (const GLuint program : programs)
    {
        glDeleteProgram(program);  // ignores those that were never made
    }
}

bool LookProgram::prepare(Look look)
{
    GLuint& program = programs[static_cast<std::size_t>(look)];
    if (program != 0)
    {
        return false;
    }
    program = loadProgram(vertexNames, fragmentNames, look, kept);
    return true;
}

GLuint LookProgram::use(Look look)
{
    prepare(look);
    const GLuint program = programs[static_cast<std::size_t>(look)];
    glUseProgram(program);

    // Clouds and film grain keep moving. Start over every few hours, before precision runs out.
    glUniform1f(glGetUniformLocation(program, "lookTime"),
                static_cast<float>(std::fmod(glfwGetTime(), 10000.0)));
    return program;
}

} // namespace engine
