#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/screenshot.hpp"

namespace engine
{

// Where the finished picture goes: into the window, or into a LargePicture while there is one. Everything
// that has drawn into a texture of its own calls this to go on with the picture.
void bindDrawTarget();

// A picture that may be larger than the window. While this lives, everything is drawn into it instead, at
// twice its width and height. read() makes each pixel the average of these four, so that thin things stay
// smooth. Only one at a time.
class LargePicture
{
public:
    // Throws std::runtime_error if the graphics card cannot do it.
    LargePicture(int width, int height);
    ~LargePicture();
    LargePicture(const LargePicture&) = delete;
    LargePicture& operator=(const LargePicture&) = delete;

    // The size to draw at.
    int drawWidth() const;
    int drawHeight() const;

    Picture read();

private:
    void release();

    int width;
    int height;
    GLuint framebuffers[3] = {};   // what we draw into, the same without extra samples, and the small one
    GLuint renderbuffers[4] = {};  // the colours of these, and the depth of the first
};

} // namespace engine
