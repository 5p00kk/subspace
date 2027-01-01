#include "corridor_visit.hpp"

using namespace engine;

static const GroundShape levelFloor;

CorridorVisit::CorridorVisit()
    : camera(Corridor::start())
{
    walker.stand(camera, levelFloor);
}

void CorridorVisit::comeFrom(Corridor::Door door)
{
    camera = Corridor::comingFrom(door);
    walker.stand(camera, levelFloor);
}

std::optional<Corridor::Door> CorridorVisit::goal() const
{
    const glm::dvec3 place = camera.floorOffset();
    return Corridor::passed({place.x, place.z});
}

Corridor::Openings CorridorVisit::openings() const
{
    return {doors[0].open(), doors[1].open()};
}

void CorridorVisit::update(const glm::dvec2& look, const Walker::Input& steps, double seconds, Renderer& renderer, Music& music, float volume)
{
    time += seconds;
    camera.turn(look.x, look.y);
    walker.update(camera, steps, levelFloor, seconds);
    const glm::dvec3 place = camera.floorOffset();
    const glm::dvec2 allowed = Corridor::walkable({place.x, place.z}, openings());
    camera.setFloorPlace(allowed.x, allowed.y);
    for (std::size_t i = 0; i < doors.size(); ++i)
    {
        doors[i].update(glm::distance(allowed, Corridor::before(static_cast<Corridor::Door>(i))) < 2.6, seconds);
    }
    footsteps.update(walker.motion(), seconds, Ground::Tiles, music, volume);
    renderer.moveHands(walker.motion(), glm::vec2(look), static_cast<float>(seconds));
}

void CorridorVisit::draw(Renderer& renderer, int width, int height)
{
    corridor.draw(camera, openings(), time, width, height);
    renderer.drawHands(camera, 0.80f, width, height);
}
