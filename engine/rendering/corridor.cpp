#include "engine/rendering/corridor.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <cmath>

namespace engine
{

// These must match corridor.frag and sliding_door.glsl.
static const glm::dvec2 corridorHalf(1.8, 15.0);  // along x and z
static const double doorAlong[Corridor::doorCount] = {4.0, -4.0};
static const double doorSide[Corridor::doorCount] = {-1.0, 1.0};
static const double doorHalf = 1.15;

static const double margin = 0.4;  // that the walls keep us away

Corridor::Corridor()
    : programs({"fullscreen.vert"}, {"look.glsl", "sliding_door.glsl", "corridor.frag"})
{
}

void Corridor::draw(const Camera& camera, const Openings& open, double time, int width, int height)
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
    setUniform(program, "doorsOpen", glm::vec2(open[0], open[1]));
    setUniform(program, "lookTime", static_cast<float>(std::fmod(time, 1000.0)));
    screen.draw();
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
        if (place.x * doorSide[i] > corridorHalf.x + 0.05)
        {
            return static_cast<Door>(i);
        }
    }
    return std::nullopt;
}

} // namespace engine
