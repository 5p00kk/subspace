// The part of RasterRenderer that draws the lab.
#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/lab.hpp"

namespace engine
{

void RasterRenderer::drawLab(const Frame& frame)
{
    curvedRoomPrograms.use(frame.settings.look);  // takes long the first time, so not in the middle of the way there
    drawPlanter(frame);
    if (frame.geometry == Geometry::Hyperbolic)
    {
        drawCurvedLab(frame);
        return;
    }
    const GLuint program = prepare(roomPrograms, frame);
    setUniform(program, "view", glm::mat4(frame.view));
    setUniform(program, "eyePosition", glm::vec3(frame.world.worldFromCamera[3]));
    setUniform(program, "sunDirection", lightDirection(Look::Lab));
    setUniform(program, "pixelAngle", pixelSize(frame.height));
    setUniform(program, "doorOpen", frame.settings.doorOpen);

    const int pieces = frame.bentRadius > 0.0f ? 32 : 1;
    setUniform(program, "pieces", pieces);

    glEnable(GL_CULL_FACE);

    // We are inside, or look in through the door. In the door the wall is closer than the near plane.
    const bool seesThrough = frame.settings.doorOpen > 0.0f;
    if (seesThrough)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    glEnable(GL_DEPTH_CLAMP);
    setUniform(program, "box", 0);  // the room; must match lab_size.glsl
    glCullFace(GL_FRONT);
    emptyVertices.draw(36 * pieces * pieces);
    glDisable(GL_DEPTH_CLAMP);
    glDisable(GL_BLEND);
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
}

void RasterRenderer::drawPlanter(const Frame& frame)
{
    if (soil.colors == 0)
    {
        GLint area[4];
        glGetIntegerv(GL_VIEWPORT, area);
        soil = makePainting({"look.glsl", "lab_size.glsl", "planter_soil.glsl", "planter_soil.frag"}, Look::Lab, 2048, 1.51f);  // must match planter_soil.glsl
        glViewport(area[0], area[1], area[2], area[3]);
        glEnable(GL_DEPTH_TEST);
    }
    const GLuint program = prepare(planterPrograms, frame);
    setTexture(program, "soilColors", 14, GL_TEXTURE_2D, soil.colors);  // the units before belong to nature
    setTexture(program, "soilSlopes", 15, GL_TEXTURE_2D, soil.slopes);
    setUniform(program, "view", glm::mat4(frame.view));
    setUniform(program, "pixelWidth", pixelSize(frame.height));
    const int soilPieces = 96;
    setUniform(program, "soilPieces", soilPieces);
    const auto drawPart = [&](int part, int vertices)
    {
        setUniform(program, "planterPart", part);
        emptyVertices.draw(vertices);
    };
    drawPart(0, 6 * 12 * 28);  // the case; must match planter.vert, like the others
    drawPart(1, 6 * soilPieces * soilPieces);
    drawPart(2, 21 * 11200);  // the blades of grass
}

void RasterRenderer::drawCurvedLab(const Frame& frame)
{
    if (curvedRoom.vertexArray == 0)
    {
        curvedRoom = uploadMesh(makeCurvedLab());
    }
    const GLuint program = prepare(curvedRoomPrograms, frame);
    setUniform(program, "view", glm::mat4(frame.view));
    setUniform(program, "pixelAngle", pixelSize(frame.height));
    setUniform(program, "doorOpen", frame.settings.doorOpen);
    glEnable(GL_CULL_FACE);
    curvedRoom.draw();
    glDisable(GL_CULL_FACE);
}

} // namespace engine
