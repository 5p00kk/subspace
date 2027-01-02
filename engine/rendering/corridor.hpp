#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/door_place.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/curtain.hpp"

#include <glm/glm.hpp>

#include <array>
#include <optional>
#include <random>

namespace engine
{

// A long, white corridor along z, with a door on each side and a small plate beside each. Somewhere on its walls is a light
// switch, and a curtain can hang at the far end. Only in flat space, in units.
class Corridor
{
public:
    enum class Door
    {
        LSystems,
        Physarum
    };
    static constexpr int doorCount = 2;
    using Openings = std::array<float, doorCount>;  // how far each door is open, from 0 to 1

    struct Switch
    {
        double side = -1.0;  // on which wall, as -1 or 1 along x
        double along = 0.0;  // where on it, in z
    };

    struct State
    {
        Openings open{};
        Switch lightSwitch;
        float switchGlow = 0.0f;  // from 0 to 1
        float outage = 0.0f;      // from 0 to 1, how much of all light is gone
        std::optional<Curtain> curtain;
        double time = 0.0;  // seconds
    };

    Corridor();

    // Where a door is open, what is in the picture already stays there: the room behind it.
    void draw(const Camera& camera, const State& state, int width, int height);

    // Somewhere else each time, but near the far end and not at a door.
    static Switch switchSomewhere(std::mt19937& random);

    // Whether we look at it from close by.
    static bool aimsAt(const Switch& lightSwitch, const Camera& camera);

    // Hangs before the wall at the far end.
    static Curtain farCurtain();

    // At one end, with everything ahead of us.
    static Camera start();

    static DoorPlace doorPlace(Door door);

    // Someone who has just come out of a door.
    static Camera comingFrom(Door door);

    // On the floor before it, along x and z.
    static glm::dvec2 before(Door door);

    // The nearest place where we can walk. That leads a little way into an open door.
    static glm::dvec2 walkable(glm::dvec2 place, const Openings& open);

    // Which door we have gone through.
    static std::optional<Door> passed(glm::dvec2 place);

private:
    void drawCurtain(const Camera& camera, const Curtain& curtain, float aspect);

    LookProgram programs;
    LookProgram curtainPrograms;
    EmptyVertices screen;
};

} // namespace engine
