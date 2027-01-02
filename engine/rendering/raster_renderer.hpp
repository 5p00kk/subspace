#pragma once

#include "engine/core/box.hpp"
#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/core/painting.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/line_painter.hpp"
#include "engine/objects/mold_painter.hpp"
#include "engine/objects/mountain_land.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/render_settings.hpp"

#include <cstddef>
#include <future>
#include <memory>
#include <vector>

namespace engine
{

// Draws spaces where light travels in straight lines (flat and hyperbolic) as
// ordinary triangles and lines.
class RasterRenderer
{
public:
    // Keeps references to both painters.
    RasterRenderer(const std::vector<Box>& boxes, MoldPainter& moldPainter, LinePainter& linePainter);
    ~RasterRenderer();
    RasterRenderer(const RasterRenderer&) = delete;
    RasterRenderer& operator=(const RasterRenderer&) = delete;

    // "nature" may be null in the simple look.
    void draw(const Camera& camera, const Nature* nature, const RenderSettings& settings, int width,
              int height);

    // Begins with that in the background. It takes a few seconds.
    void prepareMoon();

    // Made when the moon look is first used.
    MoonLand& moonLand();

    // The same for the mountain look.
    void prepareMountain();
    MountainLand& mountainLand();

    // Makes what this look needs in this space, so that the first picture takes no longer than others.
    // Only does a small part of that in each call, and returns false until all is done.
    bool prepare(Look look, Geometry geometry);

private:
    std::vector<LookProgram*> programsOf(Look look, Geometry geometry);
    bool prepareMoonABit(Geometry geometry);
    bool prepareMountainABit(Geometry geometry);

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
        LineMesh lineTile;  // for the glitch look
        std::vector<glm::dmat4> tileModels;
    };

    static World makeWorld(Geometry geometry, const std::vector<Box>& boxes);
    static void destroyWorld(World& world);
    static std::vector<Object> makeRockObjects(Geometry geometry);

    // What everything in one picture needs.
    struct Frame
    {
        const Nature& nature;
        const RenderSettings& settings;
        Geometry geometry;
        glm::dmat4 view;
        glm::mat4 projection;
        ViewInWorld world;
        float aspect;
        int height;
        glm::dmat4 bentView;  // see project.glsl
        float bentRadius;     // or 0
    };

    static glm::mat4 makeProjection(Geometry geometry, float aspect, Look look);
    void drawSimple(const World& world, const glm::dmat4& view, const glm::mat4& projection);

    // The parts of all other looks.
    static GLuint prepare(LookProgram& programs, const Frame& frame);
    static bool isVisible(const Frame& frame, std::size_t index);
    static float glowOf(const Frame& frame, std::size_t index);  // in the dark look
    void drawWorld(const Frame& frame, World& world);
    void drawTrees(const Frame& frame);
    void drawSand(const Frame& frame, const World& world);
    void drawRocks(const Frame& frame, World& world);
    void drawSky(const Frame& frame);
    void drawLab(const Frame& frame);
    void drawPlanter(const Frame& frame);
    void drawCurvedLab(const Frame& frame);
    void drawSparks(const Frame& frame, int width);  // out of the socket of a terminal
    void drawMold(const Frame& frame);
    void drawLines(const Frame& frame, const World& world, int width);  // all of the glitch look
    void drawMoonSky(const Frame& frame);
    void drawMoonLand(const Frame& frame);
    void drawMountain(const Frame& frame);
    void drawCloudPicture(const Frame& frame, int width);
    void drawMountainSky(const Frame& frame);
    void drawPeaks(const Frame& frame);

    // Gives a program what the sky, the clouds and the far mountains need to know about us.
    static void setLand(GLuint program, const Frame& frame);
    static void setSight(GLuint program, const Frame& frame);
    void drawBackground();

    LinePainter& linePainter;
    LookProgram simplePrograms;
    LookProgram sandPrograms;
    LookProgram treePrograms;
    LookProgram skyPrograms;
    LookProgram rockPrograms;
    LookProgram roomPrograms;
    LookProgram curvedRoomPrograms;  // the same in hyperbolic space
    LookProgram planterPrograms;
    Painting soil;  // in the planter
    Mesh curvedRoom;                // made once it is needed
    LookProgram sparkPrograms;
    LookProgram moonSkyPrograms;
    LookProgram moonGroundPrograms;
    LookProgram moonStonePrograms;
    std::future<NoiseMaps> noiseMaps;  // for the moon and the mountain
    std::unique_ptr<NoiseTextures> noise;
    void prepareNoise();
    const NoiseTextures& sharedNoise();
    std::future<MoonMeshes> moonMeshes;
    std::unique_ptr<MoonLand> moon;
    LookProgram mountainGroundPrograms;
    LookProgram mountainThingPrograms;
    LookProgram mountainPeakPrograms;
    LookProgram mountainDepthPrograms;
    LookProgram mountainCloudPrograms;
    LookProgram mountainSkyPrograms;
    LookProgram mountainFlakePrograms;
    std::future<MountainMeshes> mountainMeshes;
    std::future<std::vector<float>> cloudMap;
    std::unique_ptr<MountainLand> mountain;

    // The clouds are drawn in here first. It is smaller than the window, because they are slow and soft.
    struct CloudPicture
    {
        GLuint framebuffer = 0;
        GLuint color = 0;
        GLuint depth = 0;
        int width = 0;
        int height = 0;
    };
    CloudPicture cloudPicture;
    MoldPainter& moldPainter;
    EmptyVertices emptyVertices;
    World flatWorld;
    World hyperbolicWorld;
};

} // namespace engine
