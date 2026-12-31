#include "engine/rendering/film.hpp"

#include "engine/core/uniforms.hpp"

namespace engine
{

Film::Film()
    : programs({"fullscreen.vert"}, {"look.glsl", "film.frag"}),
      whitePrograms({"fullscreen.vert"}, {"white.frag"})
{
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

void Film::whiten(float white, bool blackout, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const GLuint program = whitePrograms.use(Look::Simple);  // the same for all of them
    setUniform(program, "white", white);
    setUniform(program, "blackout", blackout);
    setUniform(program, "aspect", static_cast<float>(width) / static_cast<float>(height));
    screen.draw();
    glDisable(GL_BLEND);
}

} // namespace engine
