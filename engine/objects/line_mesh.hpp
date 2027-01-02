#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/line_drawing.hpp"

namespace engine
{

// A line drawing on the GPU.
class LineMesh
{
public:
    LineMesh() = default;
    ~LineMesh();
    LineMesh(LineMesh&& other) noexcept;
    LineMesh(const LineMesh&) = delete;
    LineMesh& operator=(const LineMesh&) = delete;

    // Can be called again and again, for lines that move.
    void upload(const LineDrawing& drawing, GLenum usage = GL_STATIC_DRAW);

    void drawLines() const;
    void drawDots() const;
    bool hasDots() const;
    float boldness() const;  // see LineDrawing

private:
    GLuint buffers[2] = {};  // lines, dots
    GLuint vertexArrays[2] = {};
    GLsizei lineCount = 0;
    GLsizei dotCount = 0;
    float ownBoldness = 1.0f;
};

} // namespace engine
