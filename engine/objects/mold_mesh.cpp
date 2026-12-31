#include "engine/objects/mold_mesh.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace engine
{

MoldMesh::~MoldMesh()
{
    glDeleteBuffers(2, buffers);
    glDeleteVertexArrays(2, vertexArrays);
}

MoldMesh::MoldMesh(MoldMesh&& other) noexcept
    : threadCount(std::exchange(other.threadCount, 0)),
      berryCount(std::exchange(other.berryCount, 0))
{
    for (int i = 0; i < 2; ++i)
    {
        buffers[i] = std::exchange(other.buffers[i], 0u);
        vertexArrays[i] = std::exchange(other.vertexArrays[i], 0u);
    }
}

void MoldMesh::upload(const Mold& mold, GLenum usage)
{
    // Every piece of thread reads four points in a row, and the next piece starts one later.
    static_assert(sizeof(ThreadPoint) == 6 * sizeof(float));
    static_assert(sizeof(Berry) == 5 * sizeof(float));
    threadCount = std::max(static_cast<GLsizei>(mold.threads.size()) - 3, 0);
    berryCount = static_cast<GLsizei>(mold.berries.size());

    if (buffers[0] == 0)
    {
        glGenBuffers(2, buffers);
        glGenVertexArrays(2, vertexArrays);
        const auto readNumbers = [](GLuint location, GLint count, std::size_t stride, std::size_t offset)
        {
            glEnableVertexAttribArray(location);
            glVertexAttribPointer(location, count, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride),
                                  reinterpret_cast<const void*>(offset));
            glVertexAttribDivisor(location, 1);
        };
        glBindVertexArray(vertexArrays[0]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
        for (GLuint i = 0; i < 4; ++i)
        {
            readNumbers(i, 4, sizeof(ThreadPoint), i * sizeof(ThreadPoint));
        }
        readNumbers(4, 2, sizeof(ThreadPoint), sizeof(ThreadPoint) + offsetof(ThreadPoint, glow));
        readNumbers(5, 2, sizeof(ThreadPoint), 2 * sizeof(ThreadPoint) + offsetof(ThreadPoint, glow));

        glBindVertexArray(vertexArrays[1]);
        glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
        readNumbers(0, 4, sizeof(Berry), 0);
        readNumbers(1, 1, sizeof(Berry), offsetof(Berry, shade));
        glBindVertexArray(0);
    }
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mold.threads.size() * sizeof(ThreadPoint)),
                 mold.threads.data(), usage);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mold.berries.size() * sizeof(Berry)),
                 mold.berries.data(), usage);
}

void MoldMesh::drawThreads(bool solid) const
{
    glBindVertexArray(vertexArrays[0]);
    glDrawArraysInstanced(GL_TRIANGLES, 0, solid ? 18 : 6, threadCount);
}

void MoldMesh::drawBerries() const
{
    glBindVertexArray(vertexArrays[1]);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, berryCount);
}

bool MoldMesh::isEmpty() const
{
    return threadCount == 0;
}

} // namespace engine
