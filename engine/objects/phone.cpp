#include "engine/objects/phone.hpp"

#include "engine/core/look.hpp"
#include "engine/core/shader.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engine
{

Phone::Phone()
    : program(loadProgram({"fullscreen.vert"}, {"look.glsl", "phone.frag"}, Look::Pretty))
{
    glGenVertexArrays(1, &emptyVertexArray);
}

Phone::~Phone()
{
    glDeleteVertexArrays(1, &emptyVertexArray);
    glUseProgram(0);
    glDeleteProgram(program);
}

void Phone::draw(const glm::dquat& place, const glm::vec3& moments, int width, int height) const
{
    // A box with sides a, b, c has moments b^2 + c^2, a^2 + c^2 and a^2 + b^2 (times a
    // constant). Solve that for the sides, so that it really would spin like this.
    const float sum = moments.x + moments.y + moments.z;
    glm::vec3 size = glm::sqrt(glm::max(0.5f * sum - moments, 0.0f));
    size *= 1.2f / glm::length(size);  // keeps the corners inside the circle
    size = glm::max(size, 0.06f);

    const glm::mat3 rotation(glm::mat3_cast(place));
    const int side = std::min(width, height) * 3 / 10;
    const int margin = side / 12;
    glViewport(width - side - margin, margin, side, side);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);
    glUniformMatrix3fv(glGetUniformLocation(program, "phoneRotation"), 1, GL_FALSE,
                       glm::value_ptr(rotation));
    glUniform3fv(glGetUniformLocation(program, "halfSize"), 1, glm::value_ptr(size));
    glBindVertexArray(emptyVertexArray);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glViewport(0, 0, width, height);
}

std::string describePlace(const glm::dquat& place)
{
    const char* names[] = {"half a turn about red", "half a turn about green",
                           "half a turn about blue", "upright"};
    const double parts[] = {place.x, place.y, place.z, place.w};
    int largest = 0;
    for (int i = 1; i < 4; ++i)
    {
        if (std::abs(parts[i]) > std::abs(parts[largest]))
        {
            largest = i;
        }
    }

    const double size = std::min(std::abs(parts[largest]), 1.0);
    const double degrees = glm::degrees(2.0 * std::acos(size));
    char text[96];
    std::snprintf(text, sizeof(text), "%s, off by %.0f degrees", names[largest], degrees);
    return text;
}

bool canBeSolid(const glm::vec3& moments)
{
    const float largest = std::max(moments.x, std::max(moments.y, moments.z));
    return 2.0f * largest <= moments.x + moments.y + moments.z + 1e-4f;
}

} // namespace engine
