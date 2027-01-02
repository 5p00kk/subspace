#include "engine/rendering/corridor.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace engine
{

// These must match corridor.frag and sliding_door.glsl.
static const glm::dvec2 corridorHalf(1.8, 15.0);  // along x and z
static const double doorAlong[Corridor::doorCount] = {4.0, -4.0};
static const double doorSide[Corridor::doorCount] = {-1.0, 1.0};
static const double doorHalf = 1.15;
static const double switchHeight = 1.35;

static const double margin = 0.4;  // that the walls keep us away

Corridor::Corridor()
    : programs({"fullscreen.vert"}, {"look.glsl", "curtain_light.glsl", "sliding_door.glsl", "corridor.frag"}),
      curtainPrograms({"project.glsl", "plant_place.glsl", "cloth.glsl", "curtain.vert"}, {"look.glsl", "curtain_light.glsl", "cloth.glsl", "curtain.frag"})
{
}

void Corridor::draw(const Camera& camera, const State& state, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    const GLuint program = programs.use(Look::Simple);  // it has only this one
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    setUniform(program, "worldFromCamera", glm::mat4(glm::inverse(camera.view())));
    setUniform(program, "tanHalf", tanHalfView * glm::vec2(aspect, 1.0f));
    setUniform(program, "pixelAngle", pixelSize(height));
    setUniform(program, "doorsOpen", glm::vec2(state.open[0], state.open[1]));
    setUniform(program, "lookTime", static_cast<float>(std::fmod(state.time, 1000.0)));
    setUniform(program, "switchPlace", glm::vec2(state.lightSwitch.side, state.lightSwitch.along));
    setUniform(program, "switchGlow", state.switchGlow);
    setUniform(program, "outage", state.outage);
    setUniform(program, "curtainLight", state.curtain ? state.curtain->light : 0.0f);
    if (state.curtain)
    {
        setUniform(program, "curtainPlace", state.curtain->position);
        setUniform(program, "curtainFacing", glm::vec2(std::sin(state.curtain->yaw), std::cos(state.curtain->yaw)));
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    screen.draw();
    glDisable(GL_BLEND);
    if (state.curtain)
    {
        drawCurtain(camera, *state.curtain, aspect);
    }
}

void Corridor::drawCurtain(const Camera& camera, const Curtain& curtain, float aspect)
{
    // Nothing else in here has any depth.
    const GLuint program = curtainPrograms.use(Look::Simple);
    setUniform(program, "hyperbolic", false);
    setUniform(program, "unitsPerRadius", unitsPerRadius(Geometry::Flat));
    setUniform(program, "modelView", glm::mat4(camera.view() * placeOnFloor(Geometry::Flat, glm::dvec3(curtain.position))));
    setUniform(program, "projection", glm::perspective(verticalFieldOfView, aspect, 0.05f, 100.0f));
    setUniform(program, "scale", 1.0f);
    setUniform(program, "yaw", curtain.yaw);
    setUniform(program, "halfOpen", curtain.open);
    setUniform(program, "light", curtain.light);
    setUniform(program, "eye", eyeBefore(curtain, camera));
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    // What is behind it, the cloth and its rail; must match curtain.vert.
    const int corners[] = {6, 6 * 2 * 90 * 16, 6};
    for (int part = 0; part < 3; ++part)
    {
        setUniform(program, "part", part);
        screen.draw(corners[part]);
    }
    glDisable(GL_DEPTH_TEST);
}

Corridor::Switch Corridor::switchSomewhere(std::mt19937& random)
{
    while (true)
    {
        Switch place;
        place.side = std::bernoulli_distribution()(random) ? 1.0 : -1.0;
        place.along = std::uniform_real_distribution<double>(-12.5, -6.5)(random);
        bool free = true;
        for (int i = 0; i < doorCount; ++i)
        {
            free = free && (place.side != doorSide[i] || std::abs(place.along - doorAlong[i]) > doorHalf + 0.6);
        }
        if (free)
        {
            return place;
        }
    }
}

bool Corridor::aimsAt(const Switch& lightSwitch, const Camera& camera)
{
    return camera.looksAt(glm::dvec4(lightSwitch.side * corridorHalf.x, switchHeight, lightSwitch.along, 1.0), 0.22, 3.5);
}

Curtain Corridor::farCurtain()
{
    Curtain curtain;
    curtain.position = glm::vec3(0.0f, 0.0f, 0.02 - corridorHalf.y);
    return curtain;
}

Camera Corridor::start()
{
    return Camera(Geometry::Flat, glm::dvec3(0.0, 0.0, corridorHalf.y - 1.5), 0.0);
}

Camera Corridor::comingFrom(Door door)
{
    const int i = static_cast<int>(door);
    Camera camera(Geometry::Flat, glm::dvec3(doorSide[i] * (corridorHalf.x - 0.6), 0.0, doorAlong[i]), 0.0);
    camera.turn(doorSide[i] * glm::radians(90.0), 0.0);
    return camera;
}

DoorPlace Corridor::doorPlace(Door door)
{
    return {before(door), {doorSide[static_cast<int>(door)], 0.0}};
}

glm::dvec2 Corridor::before(Door door)
{
    const int i = static_cast<int>(door);
    return {doorSide[i] * corridorHalf.x, doorAlong[i]};
}

glm::dvec2 Corridor::walkable(glm::dvec2 place, const Openings& open)
{
    glm::dvec2 low = margin - corridorHalf;
    glm::dvec2 high = corridorHalf - margin;
    for (int i = 0; i < doorCount; ++i)
    {
        const double room = doorHalf * static_cast<double>(open[static_cast<std::size_t>(i)]) - 0.3;
        if (std::abs(place.y - doorAlong[i]) < room)
        {
            (doorSide[i] < 0.0 ? low.x : high.x) = doorSide[i] * (corridorHalf.x + 0.6);
        }

        // Once we are between the leaves we cannot go sideways.
        const bool between = place.x * doorSide[i] > corridorHalf.x - margin + 0.15 && std::abs(place.y - doorAlong[i]) < doorHalf;
        if (between && room > 0.0)
        {
            place.y = glm::clamp(place.y, doorAlong[i] - 0.99 * room, doorAlong[i] + 0.99 * room);
            (doorSide[i] < 0.0 ? low.x : high.x) = doorSide[i] * (corridorHalf.x + 0.6);
        }
    }
    return glm::clamp(place, low, high);
}

std::optional<Corridor::Door> Corridor::passed(glm::dvec2 place)
{
    for (int i = 0; i < doorCount; ++i)
    {
        if (place.x * doorSide[i] > corridorHalf.x)
        {
            return static_cast<Door>(i);
        }
    }
    return std::nullopt;
}

} // namespace engine
