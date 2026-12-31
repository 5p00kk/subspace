#pragma once

#include "engine/core/gl.hpp"

#include <glm/glm.hpp>

#include <span>

namespace engine
{

// Give a shader program one of its values, by name. The program must be the selected one.
// Names that it does not use are ignored.
void setUniform(GLuint program, const char* name, bool value);
void setUniform(GLuint program, const char* name, int value);
void setUniform(GLuint program, const char* name, float value);
void setUniform(GLuint program, const char* name, const glm::vec2& value);
void setUniform(GLuint program, const char* name, const glm::vec3& value);
void setUniform(GLuint program, const char* name, const glm::vec4& value);
void setUniform(GLuint program, const char* name, const glm::mat3& value);
void setUniform(GLuint program, const char* name, const glm::mat4& value);

// The same for whole lists, from a vector or an array.
void setUniforms(GLuint program, const char* name, std::span<const int> values);
void setUniforms(GLuint program, const char* name, std::span<const float> values);
void setUniforms(GLuint program, const char* name, std::span<const glm::vec2> values);
void setUniforms(GLuint program, const char* name, std::span<const glm::vec3> values);
void setUniforms(GLuint program, const char* name, std::span<const glm::vec4> values);
void setUniforms(GLuint program, const char* name, std::span<const glm::mat4> values);

// Puts a texture where the program can read it. Every texture needs a unit of its own.
void setTexture(GLuint program, const char* name, int unit, GLenum kind, GLuint texture);

} // namespace engine
