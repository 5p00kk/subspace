#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/mold.hpp"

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

} // namespace engine
