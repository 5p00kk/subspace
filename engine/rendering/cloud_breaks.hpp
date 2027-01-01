#pragma once

#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Where light falls through the clouds of the jungle. They drift, so it is drawn again for every frame:
// a small map of the land around us, which is much faster than to ask the clouds for every pixel.
class CloudBreaks
{
public:
    CloudBreaks();
    ~CloudBreaks();
    CloudBreaks(const CloudBreaks&) = delete;
    CloudBreaks& operator=(const CloudBreaks&) = delete;

    // "eyePlace" is from ViewInWorld.
    void draw(const glm::vec3& eyePlace);

    GLuint map() const;

private:
    LookProgram programs;
    GLuint texture = 0;
    GLuint framebuffer = 0;
    EmptyVertices screen;
};

} // namespace engine
