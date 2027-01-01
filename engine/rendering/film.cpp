#include "engine/rendering/film.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <utility>

namespace engine
{

Film::Film()
    : programs({"fullscreen.vert"}, {"look.glsl", "film.frag"}),
      blackPrograms({"fullscreen.vert"}, {"black.frag"}),
      warpPrograms({"fullscreen.vert"}, {"warp.frag"}),
      remainPrograms({"fullscreen.vert"}, {"remain.frag"})
{
}

Film::~Film()
{
    glDeleteTextures(3, pictures);
}

void Film::makePictures(int width, int height)
{
    if (width == pictureWidth && height == pictureHeight)
    {
        return;
    }
    pictureWidth = width;
    pictureHeight = height;
    glDeleteTextures(3, pictures);
    glGenTextures(3, pictures);
    for (const GLuint picture : pictures)
    {
        glBindTexture(GL_TEXTURE_2D, picture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    }
}

void Film::remain(const RenderSettings& settings, const Camera& camera, int width, int height)
{
    glActiveTexture(GL_TEXTURE0);
    makePictures(width, height);
    const bool remains = settings.remains > 0.0f;
    if (remains && !remained)
    {
        std::swap(pictures[0], pictures[1]);
        takenTurning = lastTurning;
        takenPlace = lastPlace;
    }
    remained = remains;
    lastTurning = camera.turning();
    lastPlace = camera.floorOffset();
    if (!remains)
    {
        glBindTexture(GL_TEXTURE_2D, pictures[0]);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
        return;
    }

    // Turning only moves the old picture across the screen. After a few steps nothing in it is in its
    // place any more, so walking makes it go away sooner.
    const float walked = static_cast<float>(glm::length(lastPlace - takenPlace));
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const GLuint program = remainPrograms.use(Look::Simple);  // the same for all of them
    setTexture(program, "before", 0, GL_TEXTURE_2D, pictures[1]);
    setUniform(program, "intoBefore", glm::mat3(glm::transpose(takenTurning) * lastTurning));
    setUniform(program, "halfView", tanHalfView * glm::vec2(static_cast<float>(width) / static_cast<float>(height), 1.0f));
    setUniform(program, "remains", settings.remains * (1.0f - glm::smoothstep(0.0f, 0.5f, walked)));
    screen.draw();
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void Film::warp(const RenderSettings& settings, int width, int height)
{
    glActiveTexture(GL_TEXTURE0);
    makePictures(width, height);
    glBindTexture(GL_TEXTURE_2D, pictures[2]);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    const GLuint program = warpPrograms.use(Look::Simple);
    setTexture(program, "picture", 0, GL_TEXTURE_2D, pictures[2]);
    setUniform(program, "aspect", static_cast<float>(width) / static_cast<float>(height));
    setUniform(program, "waveAge", settings.waveAge);
    setUniform(program, "waveStrength", settings.waveStrength);
    setUniform(program, "rush", settings.rush);
    setUniform(program, "gray", settings.gray);
    screen.draw();
}

void Film::draw(Look look, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);  // 2 * film * picture
    const GLuint program = programs.use(look);
    setUniform(program, "aspect", static_cast<float>(width) / static_cast<float>(height));
    screen.draw();
    glDisable(GL_BLEND);
}

void Film::darken(const RenderSettings& settings, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const GLuint program = blackPrograms.use(Look::Simple);  // the same for all of them
    setUniform(program, "black", settings.blackout ? 1.0f : settings.black);
    setUniform(program, "blackAround", settings.blackAround);
    setUniforms(program, "corners", settings.brightCorners);
    setUniform(program, "pictureSize", glm::vec2(width, height));
    screen.draw();
    glDisable(GL_BLEND);
}

} // namespace engine
