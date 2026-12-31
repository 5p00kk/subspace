#include "engine/core/uniforms.hpp"

#include <glm/gtc/type_ptr.hpp>

namespace engine
{

void setUniform(GLuint program, const char* name, bool value)
{
    setUniform(program, name, value ? 1 : 0);
}

void setUniform(GLuint program, const char* name, int value)
{
    glUniform1i(glGetUniformLocation(program, name), value);
}

void setUniform(GLuint program, const char* name, float value)
{
    glUniform1f(glGetUniformLocation(program, name), value);
}

void setUniform(GLuint program, const char* name, const glm::vec2& value)
{
    glUniform2fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

void setUniform(GLuint program, const char* name, const glm::vec3& value)
{
    glUniform3fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

void setUniform(GLuint program, const char* name, const glm::vec4& value)
{
    glUniform4fv(glGetUniformLocation(program, name), 1, glm::value_ptr(value));
}

void setUniform(GLuint program, const char* name, const glm::mat3& value)
{
    glUniformMatrix3fv(glGetUniformLocation(program, name), 1, GL_FALSE, glm::value_ptr(value));
}

void setUniform(GLuint program, const char* name, const glm::mat4& value)
{
    glUniformMatrix4fv(glGetUniformLocation(program, name), 1, GL_FALSE, glm::value_ptr(value));
}

void setUniforms(GLuint program, const char* name, std::span<const int> values)
{
    glUniform1iv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()), values.data());
}

void setUniforms(GLuint program, const char* name, std::span<const float> values)
{
    glUniform1fv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()), values.data());
}

void setUniforms(GLuint program, const char* name, std::span<const glm::vec2> values)
{
    glUniform2fv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()),
                 reinterpret_cast<const float*>(values.data()));
}

void setUniforms(GLuint program, const char* name, std::span<const glm::vec3> values)
{
    glUniform3fv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()),
                 reinterpret_cast<const float*>(values.data()));
}

void setUniforms(GLuint program, const char* name, std::span<const glm::vec4> values)
{
    glUniform4fv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()),
                 reinterpret_cast<const float*>(values.data()));
}

void setUniforms(GLuint program, const char* name, std::span<const glm::mat4> values)
{
    glUniformMatrix4fv(glGetUniformLocation(program, name), static_cast<GLsizei>(values.size()), GL_FALSE,
                       reinterpret_cast<const float*>(values.data()));
}

void setTexture(GLuint program, const char* name, int unit, GLenum kind, GLuint texture)
{
    glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
    glBindTexture(kind, texture);
    glActiveTexture(GL_TEXTURE0);
    setUniform(program, name, unit);
}

} // namespace engine
