#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/floor.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/cave.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/rocks.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

namespace engine
{

static const float floorFadeEnd = 29.0f;  // units; the tiles reach a little farther

static glm::mat4 makeProjection(Geometry geometry, float aspect)
{
    double nearPlane = 0.05;
    double farPlane = 200.0;  // the mountains of the moon are far away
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
    destroyMesh(world.caveRock);
    destroyMesh(world.caveLights);
}

RasterRenderer::RasterRenderer(const std::vector<Box>& boxes, MoldPainter& painter)
    : simplePrograms({"basic.vert"}, {"basic.frag"}),
      sandPrograms({"project.glsl", "cave_shape.glsl", "ground.glsl", "sand.vert"},
                   natureShader({"ash.glsl", "moss.glsl", "ground_color.glsl", "space.glsl", "sand.frag"})),
      treePrograms({"project.glsl", "plant_place.glsl", "tree.vert"}, natureShader({"space.glsl", "tree.frag"})),
      skyPrograms({"fullscreen.vert"}, {"look.glsl", "sky.frag"}),
      rockPrograms({"project.glsl", "rock.vert"}, natureShader({"moss.glsl", "space.glsl", "rock.frag"})),
      roomPrograms({"project.glsl", "lab_size.glsl", "lab.vert"},
                   natureShader({"moss.glsl", "lab_size.glsl", "lab.glsl", "lab_room.frag"})),
      curvedRoomPrograms({"curved_lab.vert"},
                         natureShader({"moss.glsl", "lab_size.glsl", "lab.glsl", "curved_lab.glsl", "curved_lab_room.frag"})),
      cavePrograms({"project.glsl", "cave_rock.vert"}, natureShader({"cave_rock.frag"})),
      caveSkyPrograms({"fullscreen.vert"}, natureShader({"cave_sky.frag"})),
      caveLightPrograms({"project.glsl", "cave_lights.vert"}, {"cave_lights.frag"}),
      curtainPrograms({"project.glsl", "plant_place.glsl", "cloth.glsl", "curtain.vert"},
                      {"look.glsl", "cloth.glsl", "curtain.frag"}),
      moonSkyPrograms({"fullscreen.vert"}, {"look.glsl", "moon_sky.frag"}),
      moonGroundPrograms({"project.glsl", "moon_place.glsl", "moon_land.vert"},
                         natureShader({"moon_noise.glsl", "ash.glsl", "moss.glsl", "moon.glsl", "ground_color.glsl", "space.glsl", "moon_air.glsl", "moon_ground.frag"})),
      moonStonePrograms({"project.glsl", "moon_place.glsl", "moon_land.vert"},
                        natureShader({"moon_noise.glsl", "moon.glsl", "space.glsl", "moon_air.glsl", "moon_stone.frag"})),
      moldPainter(painter),
      flatWorld(makeWorld(Geometry::Flat, boxes)),
      hyperbolicWorld(makeWorld(Geometry::Hyperbolic, boxes))
{
}

RasterRenderer::~RasterRenderer()
{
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
    glClearColor(skyColor.r, skyColor.g, skyColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);  // nearer surfaces hide farther ones
    const glm::dmat4 view = camera.view();
    const glm::mat4 projection = makeProjection(geometry, aspect);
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
    drawWorld(frame, world);
    if (settings.curtain)
    {
        drawCurtain(frame, camera);
    }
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
    drawSand(frame, world);
    if (settings.look == Look::Jungle)
    {
        drawRocks(frame, world);
    }
    if (settings.look == Look::Cave)
    {
        drawCave(frame, world);
        return;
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
        const double halfTile = 7.0;  // from the middle of a tile to its corners, at most, in units
        if (frame.settings.look == Look::Cave && glm::length(offsetOf(frame.geometry, model[3])) > static_cast<double>(caveEnd) + halfTile)
        {
            continue;  // too dark to see
        }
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
    setUniform(program, "moldGlow", frame.settings.moldGlow);
    setUniform(program, "outage", frame.settings.outage);
    setUniform(program, "dunes", frame.geometry == Geometry::Flat ? std::clamp(1.0f - 2.0f * frame.settings.bend, 0.0f, 1.0f) : 0.0f);
    drawBackground();
}

void RasterRenderer::drawMoonSky(const Frame& frame)
{
    const GLuint program = moonSkyPrograms.use(Look::Moon);
    setUniform(program, "halfView", tanHalfView * glm::vec2(frame.aspect, 1.0f));
    setUniform(program, "cameraUp", frame.world.cameraUp);
    setUniform(program, "cameraSun", frame.world.cameraSun);
    drawBackground();
}

// Whether any of a ball can be on the screen, from its middle as the camera sees it. In hyperbolic
// space both are in the Klein model, where straight lines are straight too.
static bool isBallVisible(const glm::vec3& middle, float radius, float aspect)
{
    const glm::vec2 half = tanHalfView * glm::vec2(aspect, 1.0f);
    const float ahead = -middle.z;
    return ahead > -radius && std::abs(middle.x) < half.x * ahead + radius * std::sqrt(1.0f + half.x * half.x) &&
           std::abs(middle.y) < half.y * ahead + radius * std::sqrt(1.0f + half.y * half.y);
}

void RasterRenderer::prepareMoon()
{
    if (!moon && !moonMeshes.valid())
    {
        moonMeshes = std::async(std::launch::async, makeMoonMeshes);
    }
}

MoonLand& RasterRenderer::moonLand()
{
    if (!moon)
    {
        prepareMoon();
        moon = std::make_unique<MoonLand>(moonMeshes.get());
    }
    return *moon;
}

void RasterRenderer::drawMoonLand(const Frame& frame)
{
    const MoonLand& land = moonLand();
    const int noiseUnit = 14;  // the ones before belong to nature
    const glm::mat4 view(frame.view);
    const GLuint stones = prepare(moonStonePrograms, frame);
    land.useNoise(stones, noiseUnit);
    setUniform(stones, "view", view);
    setUniform(stones, "mostAway", 42.0f);
    setUniform(stones, "bentUnits", unitsPerRadius(Geometry::Hyperbolic));
    setUniform(stones, "stands", true);
    for (const MoonLand::Stone& stone : land.stones())
    {
        const glm::dmat4& model = stone.model[frame.geometry == Geometry::Flat ? 0 : 1];
        const glm::dvec4 middle = frame.view * model * glm::dvec4(0.0, 0.5 * stone.height / unitsPerRadius(frame.geometry), 0.0, 1.0);
        if (frame.bentRadius <= 0.0f && !isBallVisible(glm::vec3(middle / middle.w), stone.size / unitsPerRadius(frame.geometry), frame.aspect))
        {
            continue;
        }
        setUniform(stones, "model", glm::mat4(model));
        if (frame.bentRadius > 0.0f)
        {
            const glm::dmat4 turned = glm::dmat4(glm::dmat3(model));
            const glm::dvec3 position = static_cast<double>(frame.settings.bend) * glm::dvec3(model[3]);
            setUniform(stones, "bentModelView", glm::mat4(frame.bentView * placeOnFloor(Geometry::Hyperbolic, position) * turned));
        }
        setUniform(stones, "shift", 3.7f * static_cast<float>(stone.seed % 16) * glm::vec3(1.0f, 0.6f, 0.3f));
        stone.mesh.draw();
    }
    setUniform(stones, "stands", false);
    setUniform(stones, "shift", glm::vec3(0.0f));
    land.rubble().draw();

    const GLuint ground = prepare(moonGroundPrograms, frame);
    land.useNoise(ground, noiseUnit);
    setUniform(ground, "view", view);
    setUniform(ground, "mostAway", 42.0f);
    setUniform(ground, "bentUnits", unitsPerRadius(Geometry::Hyperbolic));
    setUniform(ground, "stands", false);
    land.ground().draw();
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

void RasterRenderer::drawLab(const Frame& frame)
{
    curvedRoomPrograms.use(frame.settings.look);  // takes long the first time, so not in the middle of the way there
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
    setUniform(program, "switchGlow", frame.settings.switchGlow);

    const int pieces = frame.bentRadius > 0.0f ? 32 : 1;
    setUniform(program, "pieces", pieces);

    // Which box to draw, and which of its sides to leave out; must match lab_size.glsl.
    const auto drawBox = [&](int box, GLenum hidden)
    {
        setUniform(program, "box", box);
        glCullFace(hidden);
        emptyVertices.draw(36 * pieces * pieces);
    };
    const int room = 0;
    const int planter = 1;
    glEnable(GL_CULL_FACE);
    drawBox(planter, GL_BACK);
    drawBox(room, GL_FRONT);  // we are inside
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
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
    setUniform(program, "switchGlow", frame.settings.switchGlow);
    glEnable(GL_CULL_FACE);
    curvedRoom.draw();
    glDisable(GL_CULL_FACE);
}

void RasterRenderer::makeCaveMeshes(World& world, Geometry geometry)
{
    if (world.caveRock.vertexArray == 0)
    {
        world.caveRock = uploadMesh(makeCave(geometry));
        world.caveLights = uploadMesh(makeCaveLights(geometry));
    }
}

void RasterRenderer::prepare(Look look, Geometry geometry)
{
    World& world = geometry == Geometry::Flat ? flatWorld : hyperbolicWorld;
    if (look == Look::Cave)
    {
        makeCaveMeshes(world, geometry);
    }
    if (look == Look::Lab)
    {
        (geometry == Geometry::Flat ? roomPrograms : curvedRoomPrograms).use(look);
        if (geometry == Geometry::Hyperbolic && curvedRoom.vertexArray == 0)
        {
            curvedRoom = uploadMesh(makeCurvedLab());
        }
    }
    if (look == Look::Moon)
    {
        moonLand().sunMap(geometry);
    }
    if (look == Look::Jungle && world.rocks.empty())
    {
        world.rocks = makeRockObjects(geometry);
    }
}

void RasterRenderer::drawCave(const Frame& frame, World& world)
{
    makeCaveMeshes(world, frame.geometry);
    const glm::mat4 view(frame.view);
    const GLuint program = prepare(cavePrograms, frame);
    setUniform(program, "view", view);

    // Many stones hide each other, and their light takes long to work out. See drawTrees().
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    world.caveRock.draw();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    world.caveRock.draw();

    const GLuint sky = prepare(caveSkyPrograms, frame);
    setUniform(sky, "halfView", tanHalfView * glm::vec2(frame.aspect, 1.0f));
    setUniform(sky, "worldFromCamera", frame.world.worldFromCamera);
    glDepthRange(1.0, 1.0);
    emptyVertices.draw();
    glDepthRange(0.0, 1.0);
    glDepthFunc(GL_LESS);

    const GLuint lights = caveLightPrograms.use(Look::Cave);
    setUniform(lights, "view", view);
    setUniform(lights, "outage", frame.settings.outage);
    setUniform(lights, "bentRadius", frame.bentRadius);
    setUniform(lights, "bentView", glm::mat4(frame.bentView));
    setUniform(lights, "hyperbolic", frame.geometry == Geometry::Hyperbolic);
    setUniform(lights, "unitsPerRadius", unitsPerRadius(frame.geometry));
    setUniform(lights, "projection", frame.projection);
    setUniform(lights, "pixelSize", pixelSize(frame.height));
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    world.caveLights.draw();
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void RasterRenderer::drawCurtain(const Frame& frame, const Camera& camera)
{
    const Curtain& curtain = *frame.settings.curtain;
    const glm::dmat4 model = placeOnFloor(frame.geometry, glm::dvec3(curtain.position));
    const GLuint program = curtainPrograms.use(Look::Simple);  // the same for all of them
    setUniform(program, "hyperbolic", frame.geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(frame.geometry));
    setUniform(program, "modelView", glm::mat4(frame.view * model));
    setUniform(program, "projection", frame.projection);
    setUniform(program, "scale", 1.0f);
    setUniform(program, "yaw", curtain.yaw);
    setUniform(program, "halfOpen", curtain.open);
    setUniform(program, "light", curtain.light);

    setUniform(program, "eye", eyeBefore(curtain, camera));

    // What is behind it, the cloth and its rail; must match curtain.vert.
    const int corners[] = {6, 6 * 2 * 90 * 16, 6};
    for (int part = 0; part < 3; ++part)
    {
        setUniform(program, "part", part);
        emptyVertices.draw(corners[part]);
    }
}

void RasterRenderer::drawMold(const Frame& frame)
{
    for (std::size_t i = 0; i < frame.nature.trees().size(); ++i)
    {
        const Tree& tree = frame.nature.trees()[i];
        const glm::dmat4& model = frame.nature.treeModels(frame.geometry)[i];
        MoldPainter::Place place;
        place.projection = frame.projection;

        const bool cord = frame.nature.kind(i) == TreeKind::Cord;
        const glm::dmat4 pulled = translation(frame.geometry, glm::dvec3(0.0, cord ? -frame.settings.cordPull : 0.0, 0.0)) * model;
        place.model = glm::mat4(pulled);
        place.modelView = glm::mat4(frame.view * pulled);
        place.eye = frame.world.worldFromCamera[3];
        place.scale = tree.scale;
        place.yaw = tree.yaw;
        place.tree = static_cast<int>(i);
        moldPainter.draw(frame.nature.mold(i), frame.nature, place, glowOf(frame, i), frame.height);
    }
}

} // namespace engine
