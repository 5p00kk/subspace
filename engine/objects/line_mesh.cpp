#include "engine/objects/line_mesh.hpp"

#include <cstddef>
#include <utility>

namespace engine
{

LineMesh::~LineMesh()
{
    glDeleteBuffers(2, buffers);
    glDeleteVertexArrays(2, vertexArrays);
}

LineMesh::LineMesh(LineMesh&& other) noexcept
    : lineCount(std::exchange(other.lineCount, 0)),
      dotCount(std::exchange(other.dotCount, 0)),
      ownBoldness(other.ownBoldness)
{
    for (int i = 0; i < 2; ++i)
    {
        buffers[i] = std::exchange(other.buffers[i], 0u);
        vertexArrays[i] = std::exchange(other.vertexArrays[i], 0u);
    }
}

void LineMesh::upload(const LineDrawing& drawing, GLenum usage)
{
    static_assert(sizeof(Line) == 10 * sizeof(float));
    static_assert(sizeof(Dot) == 4 * sizeof(float));
    lineCount = static_cast<GLsizei>(drawing.lines.size());
    dotCount = static_cast<GLsizei>(drawing.dots.size());
    ownBoldness = drawing.boldness;

    if (buffers[0] == 0)
    {
        glGenBuffers(2, buffers);
        glGenVertexArrays(2, vertexArrays);
        const auto readNumbers = [](GLuint location, GLint count, std::size_t stride, std::size_t offset)
        {
            glEnableVertexAttribArray(location);
            glVertexAttribPointer(location, count, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride), reinterpret_cast<const void*>(offset));
            glVertexAttribDivisor(location, 1);  // the same for all corners of one line or dot
        };
        glBindVertexArray(vertexArrays[0]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
        readNumbers(0, 4, sizeof(Line), offsetof(Line, from));
        readNumbers(1, 4, sizeof(Line), offsetof(Line, to));
        readNumbers(2, 2, sizeof(Line), offsetof(Line, light));  // and the radius
        glBindVertexArray(vertexArrays[1]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
        readNumbers(0, 4, sizeof(Dot), 0);
        glBindVertexArray(0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(drawing.lines.size() * sizeof(Line)), drawing.lines.data(), usage);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(drawing.dots.size() * sizeof(Dot)), drawing.dots.data(), usage);
}

void LineMesh::drawLines() const
{
    glBindVertexArray(vertexArrays[0]);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, lineCount);
}

void LineMesh::drawDots() const
{
    glBindVertexArray(vertexArrays[1]);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, dotCount);
}

bool LineMesh::hasDots() const
{
    return dotCount > 0;
}

float LineMesh::boldness() const
{
    return ownBoldness;
}

} // namespace engine
