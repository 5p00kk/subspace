#pragma once

#include "engine/core/gl.hpp"

namespace engine
{

// Draws triangles whose corners the vertex shader makes up by itself. OpenGL insists on a
// vertex array even then.
class EmptyVertices
{
public:
    EmptyVertices()
    {
        glGenVertexArrays(1, &vertexArray);
    }

    ~EmptyVertices()
    {
        glDeleteVertexArrays(1, &vertexArray);
    }

    EmptyVertices(const EmptyVertices&) = delete;
    EmptyVertices& operator=(const EmptyVertices&) = delete;

    // Three corners are one big triangle over the whole screen, see fullscreen.vert.
    void draw(int corners = 3, GLenum primitive = GL_TRIANGLES) const
    {
        glBindVertexArray(vertexArray);
        glDrawArrays(primitive, 0, corners);
    }

private:
    GLuint vertexArray = 0;
};

} // namespace engine
