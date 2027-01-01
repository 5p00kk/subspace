#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

#include <array>
#include <optional>

namespace engine
{

// A long, dim corridor along z, with a door on each side and a sign of small lamps at each. Only in flat space, in units.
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

    Corridor();

    void draw(const Camera& camera, const Openings& open, double time, int width, int height);

    // At one end, with everything ahead of us.
    static Camera start();

    // Someone who has just come out of a door.
    static Camera comingFrom(Door door);

    // On the floor before it, along x and z.
    static glm::dvec2 before(Door door);

    // The nearest place where we can walk. That leads a little way into an open door.
    static glm::dvec2 walkable(glm::dvec2 place, const Openings& open);

    // Which door we have gone through.
    static std::optional<Door> passed(glm::dvec2 place);

private:
    LookProgram programs;
    EmptyVertices screen;
};

} // namespace engine
