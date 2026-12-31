#include "engine/rendering/film.hpp"

namespace engine
{

Film::Film()
    : programs({"fullscreen.vert"}, {"look.glsl", "film.frag"})
{
    glGenVertexArrays(1, &emptyVertexArray);
}

Film::~Film()
{
    glDeleteVertexArrays(1, &emptyVertexArray);
}

void Film::draw(Look look, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);  // 2 * film * picture
    const GLuint program = programs.use(look);
    glUniform1f(glGetUniformLocation(program, "aspect"),
                static_cast<float>(width) / static_cast<float>(height));
    glBindVertexArray(emptyVertexArray);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
}

} // namespace engine
