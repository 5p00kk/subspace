#include "engine/objects/line_painter.hpp"

#include "engine/core/uniforms.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace engine
{

static const float cubeHalf = 0.5f;  // units

// The screen is in the middle of its front, where the other terminals have theirs.
static glm::vec3 cubeCorner(float x, float y, float z)
{
    return besideScreen(cubeHalf * glm::vec3(x, y, z - 1.0f));
}

static std::vector<Vertex> makeCube()
{
    std::vector<Vertex> vertices;
    for (int axis = 0; axis < 3; ++axis)
    {
        for (const float side : {-1.0f, 1.0f})
        {
            const float ways[6][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
            for (const auto& way : ways)
            {
                glm::vec3 corner;
                corner[axis] = side;
                corner[(axis + 1) % 3] = way[0];
                corner[(axis + 2) % 3] = way[1];
                const glm::vec2 onScreen = 0.5f + 0.5f * cubeHalf * glm::vec2(corner) / glm::vec2(terminalScreenHalf * terminalScreenShape, terminalScreenHalf);
                const bool front = axis == 2 && side > 0.0f;
                vertices.push_back({glm::vec4(cubeCorner(corner.x, corner.y, corner.z), 1.0f), glm::vec3(onScreen, front ? 1.0f : 0.0f)});
            }
        }
    }

    // The keyboard is black as well, and only the tops of the keys that lead somewhere are not.
    for (const KeyboardBox& box : keyboardBoxes())
    {
        const std::size_t faces[6][4] = {{4, 5, 7, 6}, {0, 1, 3, 2}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
        for (std::size_t face = 0; face < 6; ++face)
        {
            const float kind = face == 0 && box.key ? 2.0f + static_cast<float>(*box.key) : 0.0f;
            for (const std::size_t i : {0, 1, 2, 0, 2, 3})
            {
                vertices.push_back({glm::vec4(box.corners[faces[face][i]], 1.0f), glm::vec3(0.0f, 0.0f, kind)});
            }
        }
    }
    return vertices;
}

static LineDrawing makeCubeEdges()
{
    LineDrawing drawing;
    for (int axis = 0; axis < 3; ++axis)
    {
        for (const float a : {-1.0f, 1.0f})
        {
            for (const float b : {-1.0f, 1.0f})
            {
                glm::vec3 from;
                from[axis] = -1.0f;
                from[(axis + 1) % 3] = a;
                from[(axis + 2) % 3] = b;
                glm::vec3 to = from;
                to[axis] = 1.0f;
                drawing.lines.push_back({glm::vec4(cubeCorner(from.x, from.y, from.z), 1.0f), glm::vec4(cubeCorner(to.x, to.y, to.z), 1.0f)});
            }
        }
    }

    const std::vector<KeyboardBox> boxes = keyboardBoxes();
    for (std::size_t number = 0; number < boxes.size(); ++number)
    {
        // All edges of the shelf, but only the tops of the keys, and darker ones, or it would be one white patch from afar.
        const bool shelf = number == 0;
        const std::array<glm::vec3, 8>& corners = boxes[number].corners;
        for (std::size_t i = shelf ? 0 : 4; i < corners.size(); ++i)
        {
            for (const std::size_t way : {1, 2, 4})
            {
                if ((i & way) == 0)
                {
                    drawing.lines.push_back({glm::vec4(corners[i], 1.0f), glm::vec4(corners[i | way], 1.0f), shelf ? 1.0f : 0.45f});
                }
            }
        }
    }
    return drawing;
}

LinePainter::LinePainter()
    : linePrograms({"project.glsl", "plant_place.glsl", "line_place.glsl", "line.vert"}, {"line.frag"}),
      dotPrograms({"project.glsl", "plant_place.glsl", "line_place.glsl", "line_dot.vert"}, {"line_dot.frag"}),
      cubePrograms({"project.glsl", "plant_place.glsl", "line_place.glsl", "line_cube.vert"}, {"look.glsl", "line_cube.frag"})
{
}

LinePainter::~LinePainter()
{
    destroyMesh(cube);
}

void LinePainter::setPlace(GLuint program, const Place& place)
{
    setUniform(program, "hyperbolic", place.geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(place.geometry));
    setUniform(program, "projection", place.projection);
    setUniform(program, "model", place.model);
    setUniform(program, "modelView", place.modelView);
    setUniform(program, "scale", place.scale);
    setUniform(program, "yaw", place.yaw);
    setUniform(program, "halfScreen", 0.5f * place.size);
    setUniform(program, "fadeEnd", place.fadeEnd);
    setUniform(program, "bentRadius", place.bentRadius);
    setUniform(program, "bentView", place.bentView);
    setUniform(program, "bentModelView", place.bentModelView);
    setUniform(program, "rigid", place.rigid);
}

void LinePainter::drawLines(const LineMesh& mesh, const Place& place, float thickness)
{
    const GLuint program = linePrograms.use(Look::Glitch);
    setPlace(program, place);
    setUniform(program, "thickness", thickness * place.size.y);
    setUniform(program, "whiteness", 1.0f);

    // Where lines cross, the brighter one counts, so their order does not matter.
    glEnable(GL_BLEND);
    glBlendEquation(GL_MAX);
    glDepthMask(GL_FALSE);
    mesh.drawLines();
    glDepthMask(GL_TRUE);
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);
}

void LinePainter::drawDots(const LineMesh& mesh, const Place& place)
{
    if (mesh.hasDots())
    {
        setPlace(dotPrograms.use(Look::Glitch), place);
        mesh.drawDots();
    }
}

void LinePainter::drawInFront(const LineMesh& mesh, const Place& place, float thickness)
{
    const GLuint program = linePrograms.use(Look::Glitch);
    setPlace(program, place);
    const float pixels = std::max(thickness * place.size.y, 1.0f);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (const bool white : {false, true})
    {
        setUniform(program, "thickness", white ? pixels : 4.0f * pixels);
        setUniform(program, "whiteness", white ? 1.0f : 0.0f);
        mesh.drawLines();
    }
    glDisable(GL_BLEND);
}

void LinePainter::drawTerminal(const TerminalState& state, const Place& place)
{
    if (cube.vertexArray == 0)
    {
        cube = uploadMesh(makeCube());
        cubeEdges.upload(makeCubeEdges());
    }
    const GLuint program = cubePrograms.use(Look::Glitch);
    setPlace(program, place);
    setTexture(program, "screenPicture", 1, GL_TEXTURE_2D, state.screen);
    setUniform(program, "screenIsOn", state.screen != 0);
    setUniform(program, "screenGlitch", state.glitch);
    setUniform(program, "screenPower", state.power);
    setUniforms(program, "keyLights", state.keys);

    // A little farther away, so that its edges are in front of it.
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 2.0f);
    cube.draw();
    glDisable(GL_POLYGON_OFFSET_FILL);
    drawLines(cubeEdges, place, 0.0016f);
}

} // namespace engine
