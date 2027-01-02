#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/core/floor.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/rocks.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace engine
{

// The floor of the glitch look, in short pieces that can follow space while it bends.
static LineDrawing makeLineTile(Geometry geometry)
{
    const int pieces = static_cast<int>(tileSize);
    const std::vector<Vertex> corners = makeFloorTile(geometry, false);
    LineDrawing drawing;
    for (std::size_t i = 0; i + 1 < corners.size(); i += 2)
    {
        const auto at = [&](int piece)
        {
            const glm::vec4 point = glm::mix(corners[i].position, corners[i + 1].position, static_cast<float>(piece) / static_cast<float>(pieces));
            return geometry == Geometry::Hyperbolic ? point / std::sqrt(point.w * point.w - point.x * point.x - point.z * point.z) : point;
        };
        for (int piece = 0; piece < pieces; ++piece)
        {
            drawing.lines.push_back({at(piece), at(piece + 1), 0.55f});
        }
    }
    return drawing;
}

static const float floorFadeEnd = 29.0f;  // units; the tiles reach a little farther

glm::mat4 RasterRenderer::makeProjection(Geometry geometry, float aspect, Look look)
{
    double nearPlane = 0.05;
    double farPlane = look == Look::Mountain ? 9000.0 : 200.0;  // the mountains of the moon are far away, and those above the clouds farther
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
        world.boxes.push_back({uploadMesh(makeBox(geometry, box)), placeOnFloor(geometry, glm::dvec3(box.center))});
    }
    world.startTile = uploadMesh(makeFloorTile(geometry, true), GL_LINES);
    world.tile = uploadMesh(makeFloorTile(geometry, false), GL_LINES);
    world.solidTile = uploadMesh(makeSolidFloorTile(geometry));
    world.lineTile.upload(makeLineTile(geometry));
    world.tileModels = placeFloorTiles(geometry, floorRadius);
    return world;
}

std::vector<RasterRenderer::Object> RasterRenderer::makeRockObjects(Geometry geometry)
{
    std::vector<Object> objects;
    for (const Rock& rock : makeRocks())
    {
        objects.push_back({uploadMesh(rock.mesh), placeOnFloor(geometry, glm::dvec3(rock.position))});
    }
    return objects;
}

void RasterRenderer::destroyWorld(World& world)
{
    for (Object& rock : world.rocks)
    {
        destroyMesh(rock.mesh);
    }
    for (Object& box : world.boxes)
    {
        destroyMesh(box.mesh);
    }
    destroyMesh(world.startTile);
    destroyMesh(world.tile);
    destroyMesh(world.solidTile);
}

RasterRenderer::RasterRenderer(const std::vector<Box>& boxes, MoldPainter& newMoldPainter, LinePainter& newLinePainter)
    : linePainter(newLinePainter),
      simplePrograms({"basic.vert"}, {"basic.frag"}),
      sandPrograms({"project.glsl", "ground.glsl", "sand.vert"},
                   natureShader({"ash.glsl", "moss.glsl", "ground_color.glsl", "space.glsl", "sand.frag"})),
      treePrograms({"project.glsl", "plant_place.glsl", "tree.vert"}, natureShader({"space.glsl", "tree.frag"})),
      skyPrograms({"fullscreen.vert"}, {"look.glsl", "sky.frag"}),
      rockPrograms({"project.glsl", "rock.vert"}, natureShader({"moss.glsl", "space.glsl", "rock.frag"})),
      roomPrograms({"project.glsl", "lab_size.glsl", "lab.vert"},
                   natureShader({"lab_size.glsl", "planter_soil.glsl", "lab.glsl", "lab_room.frag"})),
      curvedRoomPrograms({"curved_lab.vert"},
                         natureShader({"lab_size.glsl", "planter_soil.glsl", "lab.glsl", "curved_lab.glsl", "curved_lab_room.frag"})),
      planterPrograms({"project.glsl", "lab_size.glsl", "planter_soil.glsl", "planter.vert"},
                      natureShader({"lab_size.glsl", "planter_soil.glsl", "lab.glsl", "planter.frag"})),
      sparkPrograms({"project.glsl", "plant_place.glsl", "sparks.vert"}, {"look.glsl", "sparks.frag"}),
      moonSkyPrograms({"fullscreen.vert"}, {"look.glsl", "moon_sky.frag"}),
      moonGroundPrograms({"project.glsl", "moon_place.glsl", "moon_land.vert"},
                         natureShader({"moon_noise.glsl", "ash.glsl", "moss.glsl", "moon.glsl", "ground_color.glsl", "space.glsl", "moon_air.glsl", "moon_ground.frag"})),
      moonStonePrograms({"project.glsl", "moon_place.glsl", "moon_land.vert"},
                        natureShader({"moon_noise.glsl", "moon.glsl", "space.glsl", "moon_air.glsl", "moon_stone.frag"})),
      mountainGroundPrograms({"project.glsl", "mountain_land.vert"}, natureShader({"moon_noise.glsl", "ash.glsl", "moss.glsl", "ground_color.glsl", "space.glsl", "mountain_place.glsl", "mountain_air.glsl", "mountain_snow.glsl", "mountain_ground.frag"})),
      mountainThingPrograms({"project.glsl", "mountain_land.vert"}, natureShader({"moon_noise.glsl", "ash.glsl", "moss.glsl", "ground_color.glsl", "space.glsl", "mountain_place.glsl", "mountain_air.glsl", "mountain_snow.glsl", "mountain_things.frag"})),
      mountainPeakPrograms({"mountain_peaks.vert"}, {"look.glsl", "moon_noise.glsl", "mountain_air.glsl", "mountain_peaks.frag"}),
      mountainDepthPrograms({"project.glsl", "mountain_land.vert"}, {"look.glsl", "mountain_air.glsl", "mountain_depth.frag"}),
      mountainCloudPrograms({"fullscreen.vert"}, {"look.glsl", "moon_noise.glsl", "mountain_air.glsl", "mountain_ray.glsl", "mountain_clouds.frag"}),
      mountainSkyPrograms({"fullscreen.vert"}, {"look.glsl", "mountain_air.glsl", "mountain_ray.glsl", "mountain_sky.frag"}),
      mountainFlakePrograms({"project.glsl", "mountain_flakes.vert"}, {"mountain_flakes.frag"}),
      moldPainter(newMoldPainter),
      flatWorld(makeWorld(Geometry::Flat, boxes)),
      hyperbolicWorld(makeWorld(Geometry::Hyperbolic, boxes))
{
}

RasterRenderer::~RasterRenderer()
{
    glDeleteFramebuffers(1, &cloudPicture.framebuffer);
    glDeleteTextures(1, &cloudPicture.color);
    glDeleteRenderbuffers(1, &cloudPicture.depth);
    destroyPainting(soil);
    destroyMesh(curvedRoom);
    destroyWorld(hyperbolicWorld);
    destroyWorld(flatWorld);
}

void RasterRenderer::draw(const Camera& camera, const Nature* nature, const RenderSettings& settings,
                          int width, int height)
{
    const Geometry geometry = camera.geometry();
    World& world = geometry == Geometry::Flat ? flatWorld : hyperbolicWorld;
    const float aspect = static_cast<float>(width) / static_cast<float>(height);

    glViewport(0, 0, width, height);
    const glm::vec3 behind = settings.look == Look::Glitch ? glm::vec3(0.0f) : skyColor;
    glClearColor(behind.r, behind.g, behind.b, 1.0f);
    glClear(settings.overCorridor ? GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);  // nearer surfaces hide farther ones
    const glm::dmat4 view = camera.view();
    const glm::mat4 projection = makeProjection(geometry, aspect, settings.look);
    if (settings.look == Look::Simple)
    {
        drawSimple(world, view, projection);
        return;
    }

    const bool bends = geometry == Geometry::Flat && settings.bend > 0.002f;
    Frame frame{*nature, settings, geometry, view, projection, viewInWorld(geometry, view, settings.look),
                aspect, height, bends ? camera.bentView(static_cast<double>(settings.bend)) : view,
                bends ? unitsPerRadius(Geometry::Hyperbolic) / settings.bend : 0.0f};
    if (bends)
    {
        // Far away the sky has to bend too.
        const ViewInWorld bent = viewInWorld(Geometry::Hyperbolic, frame.bentView, settings.look);
        frame.world.cameraSun = bent.cameraSun;
        frame.world.cameraUp = bent.cameraUp;
    }
    if (settings.look == Look::Glitch)
    {
        drawLines(frame, world, width);
        return;
    }
    if (settings.look == Look::Mountain)
    {
        drawCloudPicture(frame, width);
        glViewport(0, 0, width, height);
        if (geometry == Geometry::Hyperbolic || bends)
        {
            // The far mountains are not really in that space, so they are behind everything else.
            drawMountainSky(frame);
            drawPeaks(frame);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
    }
    drawWorld(frame, world);
    drawSparks(frame, width);
}

void RasterRenderer::drawWorld(const Frame& frame, World& world)
{
    const RenderSettings& settings = frame.settings;
    drawTrees(frame);
    if (settings.look == Look::Lab)
    {
        drawLab(frame);
        return;
    }
    if (settings.look == Look::Moon)
    {
        drawMoonLand(frame);
        drawMoonSky(frame);
        return;
    }
    if (settings.look == Look::Mountain)
    {
        drawMountain(frame);
        return;
    }
    drawSand(frame, world);
    if (settings.look == Look::Jungle)
    {
        drawRocks(frame, world);
    }
    drawSky(frame);
    if (settings.look == Look::Dark)
    {
        drawMold(frame);
    }
}

void RasterRenderer::drawSimple(const World& world, const glm::dmat4& view,
                                const glm::mat4& projection)
{
    glEnable(GL_CULL_FACE);  // skip triangles facing away from us
    const GLuint program = simplePrograms.use(Look::Simple);
    setUniform(program, "projection", projection);

    // Combine in doubles first: far from the origin both matrices hold huge
    // numbers that cancel out, which would jitter in floats.
    const auto drawMesh = [&view, program](const Mesh& mesh, const glm::dmat4& model)
    {
        setUniform(program, "modelView", glm::mat4(view * model));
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
    glDisable(GL_CULL_FACE);
}

void RasterRenderer::drawLines(const Frame& frame, const World& world, int width)
{
    LinePainter::Place place;
    place.geometry = frame.geometry;
    place.projection = frame.projection;
    place.size = glm::vec2(static_cast<float>(width), static_cast<float>(frame.height));
    place.bentRadius = frame.bentRadius;
    place.bentView = glm::mat4(frame.bentView);

    // What is solid comes first: it hides the lines behind it.
    const auto drawEach = [&](const auto& draw)
    {
        for (std::size_t i = 0; i < frame.nature.trees().size(); ++i)
        {
            if (!isVisible(frame, i))
            {
                continue;
            }
            const Tree& tree = frame.nature.trees()[i];
            const glm::dmat4& model = frame.nature.treeModels(frame.geometry)[i];
            LinePainter::Place own = place;
            own.model = glm::mat4(model);
            own.modelView = glm::mat4(frame.view * model);
            own.bentModelView = glm::mat4(frame.bentView * placeOnFloor(Geometry::Hyperbolic, static_cast<double>(frame.settings.bend) * glm::dvec3(tree.position)));
            own.scale = tree.scale;
            own.yaw = tree.yaw;
            own.rigid = frame.nature.kind(i) != TreeKind::Plant;
            draw(i, own);
        }
    };
    drawEach([&](std::size_t i, const LinePainter::Place& own)
    {
        if (frame.nature.kind(i) == TreeKind::Terminal)
        {
            linePainter.drawTerminal(frame.nature.terminalState(), own);
        }
        linePainter.drawDots(frame.nature.drawing(i), own);
    });

    place.fadeEnd = floorFadeEnd;
    for (const glm::dmat4& tile : world.tileModels)
    {
        // Tiles behind us, or too far away to see.
        const glm::dmat4 toCamera = frame.view * tile;
        const glm::dvec3 middle = offsetOf(frame.geometry, toCamera[3]);
        if (glm::length(middle) > static_cast<double>(floorFadeEnd) + tileSize || (middle.z > tileSize && frame.bentRadius == 0.0f))
        {
            continue;
        }
        place.model = glm::mat4(tile);
        place.modelView = glm::mat4(toCamera);
        linePainter.drawLines(world.lineTile, place, 0.0009f);
    }
    drawEach([&](std::size_t i, const LinePainter::Place& own)
    {
        linePainter.drawLines(frame.nature.drawing(i), own, 0.0014f * frame.nature.drawing(i).boldness());
    });
}

GLuint RasterRenderer::prepare(LookProgram& programs, const Frame& frame)
{
    const GLuint program = programs.use(frame.settings.look);
    frame.nature.use(program, frame.geometry);
    setUniform(program, "projection", frame.projection);
    setUniform(program, "floorEdge", floorFadeEnd);
    setUniform(program, "showGrid", frame.settings.showGrid);
    setUniform(program, "moldGlow", frame.settings.moldGlow);
    setUniform(program, "eye", frame.world.worldFromCamera[3]);
    setUniform(program, "sun", frame.world.sun);
    setUniform(program, "cameraUp", frame.world.cameraUp);
    setUniform(program, "cameraSun", frame.world.cameraSun);
    setUniform(program, "bentRadius", frame.bentRadius);
    setUniform(program, "bentView", glm::mat4(frame.bentView));
    return program;
}

// Whether any of a tree can be on the screen. None is if every corner of the box around it is
// beyond the same edge of the screen.
bool RasterRenderer::isVisible(const Frame& frame, std::size_t index)
{
    if (frame.bentRadius > 0.0f)
    {
        return true;  // it is seen elsewhere than where it is
    }
    const Tree& tree = frame.nature.trees()[index];
    const glm::mat4 toCamera(frame.view * frame.nature.treeModels(frame.geometry)[index]);
    const glm::mat4 toScreen = frame.projection * toCamera *
                               glm::rotate(glm::mat4(1.0f), tree.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    const float size = tree.scale / unitsPerRadius(frame.geometry);
    const glm::vec3 low = frame.nature.low(index) * size;
    const glm::vec3 high = frame.nature.high(index) * size;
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
    return *std::max_element(std::begin(beyond), std::end(beyond)) < 8;
}

float RasterRenderer::glowOf(const Frame& frame, std::size_t index)
{
    const RenderSettings& settings = frame.settings;
    switch (frame.nature.kind(index))
    {
    case TreeKind::Terminal:
        return settings.terminalGlow;
    case TreeKind::Cord:
        return std::max(settings.moldGlow, settings.cordGlow);
    default:
        return settings.moldGlow;
    }
}

void RasterRenderer::drawTrees(const Frame& frame)
{
    std::vector<std::size_t> visible;
    for (std::size_t i = 0; i < frame.nature.trees().size(); ++i)
    {
        if (isVisible(frame, i))
        {
            visible.push_back(i);
        }
    }

    const GLuint program = prepare(treePrograms, frame);
    const auto drawAll = [&]()
    {
        for (const std::size_t i : visible)
        {
            const Tree& tree = frame.nature.trees()[i];
            const glm::dmat4& model = frame.nature.treeModels(frame.geometry)[i];
            setUniform(program, "model", glm::mat4(model));
            setUniform(program, "modelView", glm::mat4(frame.view * model));
            setUniform(program, "rigid", frame.nature.kind(i) != TreeKind::Plant);
            const glm::dvec3 bentPosition = static_cast<double>(frame.settings.bend) * glm::dvec3(tree.position);
            setUniform(program, "bentModelView", glm::mat4(frame.bentView * placeOnFloor(Geometry::Hyperbolic, bentPosition)));
            setUniform(program, "scale", tree.scale);
            setUniform(program, "yaw", tree.yaw);
            setUniform(program, "tree", static_cast<int>(i));
            setUniform(program, "moldGlow", glowOf(frame, i));
            setUniform(program, "firstLight", frame.nature.firstLight(i));
            frame.nature.drawTree(i);
        }
    };

    // Trees cover themselves many times over. Finding the nearest leaves first means
    // the expensive lighting runs only for what is visible.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawAll();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    drawAll();
    glDepthFunc(GL_LESS);
}

void RasterRenderer::drawSand(const Frame& frame, const World& world)
{
    const GLuint program = prepare(sandPrograms, frame);
    for (const glm::dmat4& model : world.tileModels)
    {
        setUniform(program, "model", glm::mat4(model));
        setUniform(program, "modelView", glm::mat4(frame.view * model));
        world.solidTile.draw();
    }
}

void RasterRenderer::drawRocks(const Frame& frame, World& world)
{
    if (world.rocks.empty())
    {
        world.rocks = makeRockObjects(frame.geometry);
    }
    const GLuint program = prepare(rockPrograms, frame);
    for (const Object& rock : world.rocks)
    {
        setUniform(program, "model", glm::mat4(rock.model));
        setUniform(program, "modelView", glm::mat4(frame.view * rock.model));
        rock.mesh.draw();
    }
}

void RasterRenderer::drawSky(const Frame& frame)
{
    const GLuint program = skyPrograms.use(frame.settings.look);
    setUniform(program, "halfView", tanHalfView * glm::vec2(frame.aspect, 1.0f));
    setUniform(program, "cameraUp", frame.world.cameraUp);
    setUniform(program, "cameraSun", frame.world.cameraSun);
    frame.nature.useBreaks(program, 0);
    setUniform(program, "moldGlow", frame.settings.moldGlow);
    setUniform(program, "outage", frame.settings.outage);
    setUniform(program, "dunes", frame.geometry == Geometry::Flat ? std::clamp(1.0f - 2.0f * frame.settings.bend, 0.0f, 1.0f) : 0.0f);
    drawBackground();
}

void RasterRenderer::drawBackground()
{
    // As far away as possible, so that only what is still empty is drawn.
    glDepthRange(1.0, 1.0);
    glDepthFunc(GL_LEQUAL);
    emptyVertices.draw();
    glDepthFunc(GL_LESS);
    glDepthRange(0.0, 1.0);
}

// What its first picture needs.
std::vector<LookProgram*> RasterRenderer::programsOf(Look look, Geometry geometry)
{
    switch (look)
    {
    case Look::Pretty:
    case Look::Ugly:
        return {&treePrograms, &sandPrograms, &skyPrograms};
    case Look::Jungle:
        return {&treePrograms, &sandPrograms, &skyPrograms, &rockPrograms};
    case Look::Lab:
        return {&treePrograms, &planterPrograms, geometry == Geometry::Flat ? &roomPrograms : &curvedRoomPrograms};
    case Look::Moon:
        return {&treePrograms, &moonStonePrograms, &moonGroundPrograms, &moonSkyPrograms};
    case Look::Mountain:
        return {&treePrograms, &mountainThingPrograms, &mountainGroundPrograms, &mountainPeakPrograms, &mountainDepthPrograms, &mountainCloudPrograms, &mountainSkyPrograms, &mountainFlakePrograms};
    default:
        return {};
    }
}

bool RasterRenderer::prepare(Look look, Geometry geometry)
{
    for (LookProgram* const programs : programsOf(look, geometry))
    {
        if (programs->prepare(look))
        {
            return false;
        }
    }
    if (look == Look::Moon || look == Look::Mountain)
    {
        return look == Look::Moon ? prepareMoonABit(geometry) : prepareMountainABit(geometry);
    }
    World& world = geometry == Geometry::Flat ? flatWorld : hyperbolicWorld;
    if (look == Look::Lab && geometry == Geometry::Hyperbolic && curvedRoom.vertexArray == 0)
    {
        curvedRoom = uploadMesh(makeCurvedLab());
    }
    if (look == Look::Jungle && world.rocks.empty())
    {
        world.rocks = makeRockObjects(geometry);
    }
    return true;
}

void RasterRenderer::drawSparks(const Frame& frame, int width)
{
    const float since = frame.nature.terminalState().sinceSparks;
    if (since < 0.0f || since > 1.4f)
    {
        return;
    }
    const GLuint program = sparkPrograms.use(Look::Simple);  // the same for all of them
    setUniform(program, "hyperbolic", frame.geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(frame.geometry));
    setUniform(program, "projection", frame.projection);
    setUniform(program, "since", since);
    setUniform(program, "pixel", 2.0f / glm::vec2(static_cast<float>(width), static_cast<float>(frame.height)));
    setUniform(program, "thickness", 0.0016f * static_cast<float>(frame.height));
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    for (std::size_t i = 0; i < frame.nature.trees().size(); ++i)
    {
        if (frame.nature.kind(i) != TreeKind::Terminal)
        {
            continue;
        }
        const Tree& tree = frame.nature.trees()[i];
        setUniform(program, "modelView", glm::mat4(frame.view * frame.nature.treeModels(frame.geometry)[i]));
        setUniform(program, "scale", tree.scale);
        setUniform(program, "yaw", tree.yaw);
        emptyVertices.draw(6 * 68);  // must match sparks.vert
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void RasterRenderer::drawMold(const Frame& frame)
{
    for (std::size_t i = 0; i < frame.nature.trees().size(); ++i)
    {
        const Tree& tree = frame.nature.trees()[i];
        MoldPainter::Place place;
        place.projection = frame.projection;

        const bool cord = frame.nature.kind(i) == TreeKind::Cord;
        const glm::dmat4 model = translation(frame.geometry, glm::dvec3(0.0, cord ? -frame.settings.cordPull : 0.0, 0.0)) * frame.nature.treeModels(frame.geometry)[i];
        place.model = glm::mat4(model);
        place.modelView = glm::mat4(frame.view * model);
        place.eye = frame.world.worldFromCamera[3];
        place.scale = tree.scale;
        place.yaw = tree.yaw;
        place.tree = static_cast<int>(i);
        moldPainter.draw(frame.nature.mold(i), frame.nature, place, glowOf(frame, i), frame.height);
    }
}

} // namespace engine
