#pragma once

#include "engine/core/gl.hpp"

#include <functional>
#include <string>
#include <vector>

namespace engine
{

enum class Look;

// Something flat with a lot of detail that never changes, so it is painted only once. Both have mipmaps.
struct Painting
{
    GLuint colors = 0;
    GLuint slopes = 0;  // how steep it is along both sides
};

// Runs a fragment shader for a square of "size" pixels, after fullscreen.vert. It writes a colour and a height in units.
// "reach" is how far it goes from the middle to the sides, in units. "prepare" sets its uniforms.
// One that repeats has to fit beside itself.
Painting makePainting(const std::vector<std::string>& files, Look look, int size, float reach, const std::function<void(GLuint)>& prepare = [](GLuint) {}, bool repeats = false);

void destroyPainting(const Painting& painting);

} // namespace engine
