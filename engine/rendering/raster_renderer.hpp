#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/box.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/render_settings.hpp"

#include <functional>
#include <vector>

namespace engine
{

// Draws spaces where light travels in straight lines (flat and hyperbolic) as
// ordinary triangles and lines.
class RasterRenderer
{
public:
    explicit RasterRenderer(const std::vector<Box>& boxes);
    ~RasterRenderer();
    RasterRenderer(const RasterRenderer&) = delete;
    RasterRenderer& operator=(const RasterRenderer&) = delete;

    // "nature" may be null in the simple look.
    void draw(const Camera& camera, const Nature* nature, const RenderSettings& settings, int width,
              int height);

private:
    struct Object
    {
        Mesh mesh;
        glm::dmat4 model;
    };

    // The same scene, built once per geometry.
    struct World
    {
        std::vector<Object> boxes;
        std::vector<Object> rocks;  // made when the jungle look is first used
        Mesh startTile;
        Mesh tile;
        Mesh solidTile;
        std::vector<glm::dmat4> tileModels;
    };

    static World makeWorld(Geometry geometry, const std::vector<Box>& boxes);
    static void destroyWorld(World& world);
    static std::vector<Object> makeRockObjects(Geometry geometry);

    void drawSimple(const World& world, const glm::dmat4& view, const glm::mat4& projection);
    // All other looks: they differ in colours and in "nature".
    void drawPretty(World& world, const Nature& nature, Geometry geometry,
                    const glm::dmat4& view, const glm::mat4& projection, float aspect,
                    const RenderSettings& settings, int height);

    // The room around the trees, which are drawn already. "prepare" returns a program that
    // is ready to use.
    void drawLab(const glm::dmat4& view, const std::function<GLuint(LookProgram&)>& prepare,
                 int height);

    // Mold, once everything solid is drawn. "prepare" selects a program and gets it ready to
    // use. Only in flat space.
    void drawMold(const Nature& nature, const glm::dmat4& view, const std::function<void(GLuint)>& prepare,
                  int height);

    LookProgram simplePrograms;
    LookProgram sandPrograms;
    LookProgram treePrograms;
    LookProgram skyPrograms;
    LookProgram rockPrograms;
    LookProgram roomPrograms;
    MoldPainter moldPainter;
    GLuint emptyVertexArray = 0;
    World flatWorld;
    World hyperbolicWorld;
};

} // namespace engine
