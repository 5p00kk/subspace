#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/box.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/render_settings.hpp"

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
        Mesh startTile;
        Mesh tile;
        Mesh solidTile;
        std::vector<glm::dmat4> tileModels;
    };

    static World makeWorld(Geometry geometry, const std::vector<Box>& boxes);
    static void destroyWorld(World& world);

    void drawSimple(const World& world, const glm::dmat4& view, const glm::mat4& projection);
    // Pretty or ugly: they differ in colours and in "nature".
    void drawPretty(const World& world, const Nature& nature, Geometry geometry,
                    const glm::dmat4& view, const glm::mat4& projection, float aspect,
                    const RenderSettings& settings);

    LookProgram simplePrograms;
    LookProgram sandPrograms;
    LookProgram treePrograms;
    LookProgram skyPrograms;
    GLuint emptyVertexArray = 0;
    World flatWorld;
    World hyperbolicWorld;
};

} // namespace engine
