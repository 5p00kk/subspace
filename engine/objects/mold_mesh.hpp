#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/mold.hpp"

#include <functional>

namespace engine
{

// Mold on the GPU.
class MoldMesh
{
public:
    MoldMesh() = default;
    ~MoldMesh();
    MoldMesh(MoldMesh&& other) noexcept;
    MoldMesh(const MoldMesh&) = delete;
    MoldMesh& operator=(const MoldMesh&) = delete;

    // Can be called again and again, for mold that moves.
    void upload(const Mold& mold, GLenum usage = GL_STATIC_DRAW);

    // "solid" ones have round ends on every piece, which close the gaps in sharp bends.
    void drawThreads(bool solid) const;
    void drawBerries() const;
    bool isEmpty() const;

private:
    GLuint buffers[2] = {};  // threads, berries
    GLuint vertexArrays[2] = {};
    GLsizei threadCount = 0;  // of pieces
    GLsizei berryCount = 0;
};

// Draws mold over a picture in which everything else is finished.
class MoldPainter
{
public:
    MoldPainter();

    // "prepare" gets each program after it is selected, to set the uniforms.
    void draw(const MoldMesh& mesh, Look look, const std::function<void(GLuint)>& prepare);

private:
    LookProgram threadPrograms;
    LookProgram berryPrograms;
};

} // namespace engine
