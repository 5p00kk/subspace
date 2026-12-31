#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/floor.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace engine
{

static const float floorFadeEnd = 29.0f;  // units; the tiles reach a little farther

static glm::mat4 makeProjection(Geometry geometry, float aspect)
{
    double nearPlane = 0.05;
    double farPlane = 100.0;
    if (geometry == Geometry::Hyperbolic)
    {
        // The Klein model squeezes all of infinite space into a ball of radius 1.
        nearPlane = std::tanh(nearPlane * radiiPerUnit());
        farPlane = 1.0;
    }
    return glm::perspective(verticalFieldOfView, aspect, static_cast<float>(nearPlane),
                            static_cast<float>(farPlane));
}

RasterRenderer::World RasterRenderer::makeWorld(Geometry geometry, const std::vector<Box>& boxes)
{
    const double floorRadius = 34.0;  // units

    World world;
    for (const Box& box : boxes)
    {
        // Go along the floor first, then straight up from there.
        const glm::dvec3 center(box.center);
        const glm::dmat4 model = translation(geometry, glm::dvec3(center.x, 0.0, center.z)) *
                                 translation(geometry, glm::dvec3(0.0, center.y, 0.0));
        world.boxes.push_back({uploadMesh(makeBox(geometry, box)), model});
    }
    world.startTile = uploadMesh(makeFloorTile(geometry, true), GL_LINES);
    world.tile = uploadMesh(makeFloorTile(geometry, false), GL_LINES);
    world.solidTile = uploadMesh(makeSolidFloorTile(geometry));
    world.tileModels = placeFloorTiles(geometry, floorRadius);
    return world;
}

void RasterRenderer::destroyWorld(World& world)
{
    for (Object& box : world.boxes)
    {
        destroyMesh(box.mesh);
    }
    destroyMesh(world.startTile);
    destroyMesh(world.tile);
    destroyMesh(world.solidTile);
}

RasterRenderer::RasterRenderer(const std::vector<Box>& boxes)
    : simplePrograms({"basic.vert"}, {"basic.frag"}),
      sandPrograms({"ground.glsl", "sand.vert"},
                   {"look.glsl", "ground.glsl", "sand.glsl", "ash.glsl", "trees.glsl", "desert.glsl", "sand.frag"}),
      treePrograms({"tree.vert"},
                   {"look.glsl", "ground.glsl", "sand.glsl", "ash.glsl", "trees.glsl", "desert.glsl", "tree.frag"}),
      skyPrograms({"fullscreen.vert"}, {"look.glsl", "sky.frag"}),
      flatWorld(makeWorld(Geometry::Flat, boxes)),
      hyperbolicWorld(makeWorld(Geometry::Hyperbolic, boxes))
{
    glGenVertexArrays(1, &emptyVertexArray);
}

RasterRenderer::~RasterRenderer()
{
    destroyWorld(hyperbolicWorld);
    destroyWorld(flatWorld);
    glDeleteVertexArrays(1, &emptyVertexArray);
}

static void sendMatrix(GLint location, const glm::mat4& matrix)
{
    glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(matrix));
}

void RasterRenderer::draw(const Camera& camera, const Nature* nature, const RenderSettings& settings,
                          int width, int height)
{
    const Geometry geometry = camera.geometry();
    const World& world = geometry == Geometry::Flat ? flatWorld : hyperbolicWorld;
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const glm::mat4 projection = makeProjection(geometry, aspect);

    glViewport(0, 0, width, height);
    glClearColor(skyColor.r, skyColor.g, skyColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (settings.look == Look::Simple)
    {
        drawSimple(world, camera.view(), projection);
    }
    else
    {
        drawPretty(world, *nature, geometry, camera.view(), projection, aspect, settings);
    }
}

void RasterRenderer::drawSimple(const World& world, const glm::dmat4& view,
                                const glm::mat4& projection)
{
    glEnable(GL_DEPTH_TEST);  // nearer surfaces hide farther ones
    glEnable(GL_CULL_FACE);   // skip triangles facing away from us
    const GLuint simpleProgram = simplePrograms.use(Look::Simple);
    sendMatrix(glGetUniformLocation(simpleProgram, "projection"), projection);

    // Combine in doubles first: far from the origin both matrices hold huge
    // numbers that cancel out, which would jitter in floats.
    const GLint modelViewLocation = glGetUniformLocation(simpleProgram, "modelView");
    const auto drawMesh = [&view, modelViewLocation](const Mesh& mesh, const glm::dmat4& model)
    {
        sendMatrix(modelViewLocation, glm::mat4(view * model));
        mesh.draw();
    };

    for (const Object& box : world.boxes)
    {
        drawMesh(box.mesh, box.model);
    }
    drawMesh(world.startTile, world.tileModels.front());
    for (std::size_t i = 1; i < world.tileModels.size(); ++i)
    {
        drawMesh(world.tile, world.tileModels[i]);
    }
}

void RasterRenderer::drawPretty(const World& world, const Nature& nature, Geometry geometry,
                                const glm::dmat4& view, const glm::mat4& projection, float aspect,
                                const RenderSettings& settings)
{
    const bool hyperbolic = geometry == Geometry::Hyperbolic;

    // In hyperbolic space "infinitely far away" is a point with x^2 + y^2 + z^2 = w^2.
    const glm::dvec4 sun(glm::dvec3(sunDirection), hyperbolic ? 1.0 : 0.0);
    const glm::vec3 cameraSun(glm::normalize(glm::dvec3(view * sun)));
    const glm::vec3 cameraUp(glm::normalize(glm::dvec3(view * glm::dvec4(0.0, 1.0, 0.0, 0.0))));

    // Where each tree stands. The sand looks for trees nearby, so it needs the way back.
    const std::vector<glm::dmat4>& treeModels = nature.treeModels(geometry);
    std::vector<glm::mat4> treeFromWorld;
    for (const glm::dmat4& model : treeModels)
    {
        treeFromWorld.push_back(glm::mat4(inverseMovement(geometry, model)));
    }

    const glm::vec4 eye(inverseMovement(geometry, view)[3]);
    const glm::vec4 worldSun(sun);
    const auto prepare = [&](LookProgram& programs)
    {
        const GLuint program = programs.use(settings.look);
        nature.use(program, geometry);
        const auto location = [program](const char* name)
        {
            return glGetUniformLocation(program, name);
        };
        sendMatrix(location("projection"), projection);
        glUniform1i(location("hyperbolic"), hyperbolic ? 1 : 0);
        glUniform1f(location("unitsPerRadius"),
                    hyperbolic ? static_cast<float>(1.0 / radiiPerUnit()) : 1.0f);
        glUniform1f(location("floorEdge"), floorFadeEnd);
        glUniform1i(location("showGrid"), settings.showGrid ? 1 : 0);
        glUniform4fv(location("eye"), 1, glm::value_ptr(eye));
        glUniform4fv(location("sun"), 1, glm::value_ptr(worldSun));
        glUniform3fv(location("cameraUp"), 1, glm::value_ptr(cameraUp));
        glUniform3fv(location("cameraSun"), 1, glm::value_ptr(cameraSun));
        glUniformMatrix4fv(location("treeFromWorld"), static_cast<GLsizei>(treeFromWorld.size()),
                           GL_FALSE, reinterpret_cast<const float*>(treeFromWorld.data()));
        return program;
    };

    // Skip trees that are out of view. A tree is out of view if every corner of the box
    // around it is beyond the same edge of the screen.
    std::vector<std::size_t> visible;
    for (std::size_t i = 0; i < treeModels.size(); ++i)
    {
        const Tree& tree = nature.trees()[i];
        const glm::mat4 toScreen = projection * glm::mat4(view * treeModels[i]) *
                                   glm::rotate(glm::mat4(1.0f), tree.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        const float size = tree.scale * (hyperbolic ? static_cast<float>(radiiPerUnit()) : 1.0f);
        const glm::vec3 low = nature.low(i) * size;
        const glm::vec3 high = nature.high(i) * size;
        int beyond[4] = {};
        for (int corner = 0; corner < 8; ++corner)
        {
            const glm::vec4 place = toScreen * glm::vec4(corner & 1 ? high.x : low.x, corner & 2 ? high.y : low.y,
                                                         corner & 4 ? high.z : low.z, 1.0f);
            beyond[0] += place.x < -place.w;
            beyond[1] += place.x > place.w;
            beyond[2] += place.y < -place.w;
            beyond[3] += place.y > place.w;
        }
        if (std::max(std::max(beyond[0], beyond[1]), std::max(beyond[2], beyond[3])) < 8)
        {
            visible.push_back(i);
        }
    }

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    const GLuint treeProgram = prepare(treePrograms);
    const auto drawTrees = [&]()
    {
        for (const std::size_t i : visible)
        {
            const Tree& tree = nature.trees()[i];
            sendMatrix(glGetUniformLocation(treeProgram, "model"), glm::mat4(treeModels[i]));
            sendMatrix(glGetUniformLocation(treeProgram, "modelView"),
                       glm::mat4(view * treeModels[i]));
            glUniform1f(glGetUniformLocation(treeProgram, "scale"), tree.scale);
            glUniform1f(glGetUniformLocation(treeProgram, "yaw"), tree.yaw);
            glUniform1i(glGetUniformLocation(treeProgram, "tree"), static_cast<GLint>(i));
            glUniform1i(glGetUniformLocation(treeProgram, "firstLight"), nature.firstLight(i));
            nature.drawTree(i);
        }
    };

    // Trees cover themselves many times over. Finding the nearest leaves first means
    // the expensive lighting runs only for what is visible.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawTrees();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    drawTrees();
    glDepthFunc(GL_LESS);

    const GLuint sandProgram = prepare(sandPrograms);
    const GLint modelLocation = glGetUniformLocation(sandProgram, "model");
    const GLint modelViewLocation = glGetUniformLocation(sandProgram, "modelView");
    for (const glm::dmat4& model : world.tileModels)
    {
        sendMatrix(modelLocation, glm::mat4(model));
        sendMatrix(modelViewLocation, glm::mat4(view * model));
        world.solidTile.draw();
    }

    // The sky last, as far away as possible, so that only what is still empty is drawn.
    const float tanHalfView = std::tan(verticalFieldOfView * 0.5f);
    const GLuint skyProgram = skyPrograms.use(settings.look);
    glUniform2f(glGetUniformLocation(skyProgram, "halfView"), tanHalfView * aspect, tanHalfView);
    glUniform3fv(glGetUniformLocation(skyProgram, "cameraUp"), 1, glm::value_ptr(cameraUp));
    glUniform3fv(glGetUniformLocation(skyProgram, "cameraSun"), 1, glm::value_ptr(cameraSun));
    glUniform1i(glGetUniformLocation(skyProgram, "dunes"), hyperbolic ? 0 : 1);
    glDepthRange(1.0, 1.0);
    glDepthFunc(GL_LEQUAL);
    glBindVertexArray(emptyVertexArray);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthFunc(GL_LESS);
    glDepthRange(0.0, 1.0);
}

} // namespace engine
