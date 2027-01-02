#include "engine/core/painting.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/look.hpp"
#include "engine/core/shader.hpp"
#include "engine/core/uniforms.hpp"

#include <stdexcept>

namespace engine
{

// Runs a shader for every pixel of some textures.
static void fill(const std::vector<std::string>& files, const std::vector<GLuint>& targets, int size, Look look, const std::function<void(GLuint)>& prepare)
{
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    std::vector<GLenum> all;
    for (const GLuint target : targets)
    {
        all.push_back(static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + all.size()));
        glFramebufferTexture2D(GL_FRAMEBUFFER, all.back(), GL_TEXTURE_2D, target, 0);
    }
    glDrawBuffers(static_cast<GLsizei>(all.size()), all.data());
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot paint " + files.back());
    }
    glViewport(0, 0, size, size);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    const GLuint program = loadProgram({"fullscreen.vert"}, files, look);
    glUseProgram(program);
    prepare(program);
    const EmptyVertices screen;
    screen.draw();
    glUseProgram(0);
    glDeleteProgram(program);
    bindDrawTarget();
    glDeleteFramebuffers(1, &framebuffer);
}

Painting makePainting(const std::vector<std::string>& files, Look look, int size, float reach, const std::function<void(GLuint)>& prepare, bool repeats)
{
    const auto makeTexture = [size, repeats](GLenum format, GLenum channels)
    {
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        for (int level = 0; (size >> level) > 0; ++level)
        {
            // The smaller ones too, as making room for them later takes long.
            glTexImage2D(GL_TEXTURE_2D, level, static_cast<GLint>(format), size >> level, size >> level, 0, channels, GL_FLOAT, nullptr);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeats ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeats ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        return texture;
    };
    const Painting painting = {makeTexture(GL_RGBA8, GL_RGBA), makeTexture(GL_RG16F, GL_RG)};
    const GLuint heights = makeTexture(GL_R16F, GL_RED);
    fill(files, {painting.colors, heights}, size, look, prepare);
    fill({"slopes.frag"}, {painting.slopes}, size, look, [heights, reach, repeats](GLuint program)
    {
        setTexture(program, "heights", 1, GL_TEXTURE_2D, heights);
        setUniform(program, "reach", reach);
        setUniform(program, "repeats", repeats);
    });
    glDeleteTextures(1, &heights);

    for (const GLuint texture : {painting.colors, painting.slopes})
    {
        glBindTexture(GL_TEXTURE_2D, texture);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        if (glfwExtensionSupported("GL_EXT_texture_filter_anisotropic"))
        {
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.0f);  // we see it from the side
        }
    }
    return painting;
}

void destroyPainting(const Painting& painting)
{
    glDeleteTextures(1, &painting.colors);
    glDeleteTextures(1, &painting.slopes);
}

} // namespace engine
