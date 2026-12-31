#include "engine/objects/mold_painter.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

namespace engine
{

MoldPainter::MoldPainter()
    : threadPrograms({"plant_place.glsl", "thread.vert"}, natureShader({"mold.glsl", "thread.frag"})),
      berryPrograms({"plant_place.glsl", "berry.vert"}, natureShader({"mold.glsl", "berry.frag"}))
{
}

void MoldPainter::draw(const MoldMesh& mesh, const Nature& nature, const Place& place, float glow, int height)
{
    const auto prepare = [&](LookProgram& programs)
    {
        const GLuint program = programs.use(Look::Dark);
        nature.use(program, Geometry::Flat);
        setUniform(program, "projection", place.projection);
        setUniform(program, "model", place.model);
        setUniform(program, "modelView", place.modelView);
        setUniform(program, "eye", place.eye);
        setUniform(program, "scale", place.scale);
        setUniform(program, "yaw", place.yaw);
        setUniform(program, "tree", place.tree);
        setUniform(program, "moldGlow", glow);
        setUniform(program, "pixelSize", pixelSize(height));
        return program;
    };

    // Berries and thick threads hide what is behind them. Their soft edges cover part of a
    // pixel's samples, so the order is free.
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    prepare(berryPrograms);
    mesh.drawBerries();
    const GLuint threads = prepare(threadPrograms);
    setUniform(threads, "solid", true);
    mesh.drawThreads(true);
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);

    // Fine threads are laid over that. They all look alike, so their order hardly shows.
    setUniform(threads, "solid", false);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    mesh.drawThreads(false);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

} // namespace engine
