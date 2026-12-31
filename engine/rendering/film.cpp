#include "engine/rendering/film.hpp"

#include "engine/core/uniforms.hpp"

namespace engine
{

Film::Film()
    : programs({"fullscreen.vert"}, {"look.glsl", "film.frag"})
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

} // namespace engine
