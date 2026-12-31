#pragma once

#include "engine/core/gl.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <string>

namespace engine
{

// The small phone in the corner of tumbling space. Our place there is an
// orientation, and this phone is turned that way.
class Phone
{
public:
    Phone();
    ~Phone();
    Phone(const Phone&) = delete;
    Phone& operator=(const Phone&) = delete;

    void draw(const glm::dquat& place, const glm::vec3& moments, int width, int height) const;

private:
    GLuint program;
    GLuint emptyVertexArray = 0;
};

// Describes the big cube nearest to a place, in words.
std::string describePlace(const glm::dquat& place);

// Whether a solid object with these moments of inertia can exist. None of the three
// can be larger than the other two together.
bool canBeSolid(const glm::vec3& moments);

} // namespace engine
