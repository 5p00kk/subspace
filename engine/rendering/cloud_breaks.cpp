#include "engine/rendering/cloud_breaks.hpp"

#include "engine/core/uniforms.hpp"

#include <stdexcept>

namespace engine
{

static const int mapSize = 384;  // pixels

CloudBreaks::CloudBreaks()
    : programs({"fullscreen.vert"}, {"look.glsl", "cloud_breaks.frag"})
{
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, mapSize, mapSize, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
    {
        throw std::runtime_error("cannot draw the gaps in the clouds");
    }
}

CloudBreaks::~CloudBreaks()
{
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

void CloudBreaks::draw(const glm::vec3& eyePlace)
{
    const GLuint program = programs.use(Look::Jungle);
    setUniform(program, "breakEye", eyePlace);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, mapSize, mapSize);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    screen.draw();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

GLuint CloudBreaks::map() const
{
    return texture;
}

} // namespace engine
