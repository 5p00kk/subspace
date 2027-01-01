#include "engine/core/draw_target.hpp"

#include <stdexcept>

namespace engine
{

static GLuint target = 0;  // the window

void bindDrawTarget()
{
    glBindFramebuffer(GL_FRAMEBUFFER, target);
}

LargePicture::LargePicture(int pictureWidth, int pictureHeight)
    : width(pictureWidth),
      height(pictureHeight)
{
    glGenFramebuffers(3, framebuffers);
    glGenRenderbuffers(4, renderbuffers);
    const auto attach = [this](int number, GLenum place, int framebuffer, int samples, GLenum format, int size)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[framebuffer]);
        glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers[number]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, size * width, size * height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, place, GL_RENDERBUFFER, renderbuffers[number]);
    };
    attach(0, GL_COLOR_ATTACHMENT0, 0, 2, GL_RGBA8, 2);
    attach(3, GL_DEPTH_ATTACHMENT, 0, 2, GL_DEPTH_COMPONENT24, 2);
    attach(1, GL_COLOR_ATTACHMENT0, 1, 0, GL_RGBA8, 2);
    attach(2, GL_COLOR_ATTACHMENT0, 2, 0, GL_RGBA8, 1);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    bool complete = true;
    for (const GLuint framebuffer : framebuffers)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if (!complete)
    {
        release();
        throw std::runtime_error("no room for such a large picture");
    }
    target = framebuffers[0];
    bindDrawTarget();
}

LargePicture::~LargePicture()
{
    release();
}

void LargePicture::release()
{
    target = 0;
    bindDrawTarget();
    glDeleteFramebuffers(3, framebuffers);
    glDeleteRenderbuffers(4, renderbuffers);
}

int LargePicture::drawWidth() const
{
    return 2 * width;
}

int LargePicture::drawHeight() const
{
    return 2 * height;
}

Picture LargePicture::read()
{
    // Extra samples can only be joined at the same size, so this takes two steps.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffers[1]);
    glBlitFramebuffer(0, 0, 2 * width, 2 * height, 0, 0, 2 * width, 2 * height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffers[1]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffers[2]);
    glBlitFramebuffer(0, 0, 2 * width, 2 * height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[2]);
    Picture picture = readScreen(width, height);
    bindDrawTarget();
    return picture;
}

} // namespace engine
