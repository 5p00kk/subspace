#include "corridor_visit.hpp"

#include <algorithm>
#include <cmath>
#include <random>

using namespace engine;

static const GroundShape levelFloor;

CorridorVisit::CorridorVisit()
    : camera(Corridor::start())
{
    std::mt19937 random(std::random_device{}());
    state.lightSwitch = Corridor::switchSomewhere(random);
    walker.stand(camera, levelFloor);
}

void CorridorVisit::comeFrom(Corridor::Door door)
{
    camera = Corridor::comingFrom(door);
    walker.stand(camera, levelFloor);
}

void CorridorVisit::enter(Corridor::Door door, const Visitor& visitor)
{
    camera = visitor.camera;
    walker = visitor.walker;
    footsteps = visitor.footsteps;
    doors = {};
    doors[static_cast<std::size_t>(door)] = visitor.door;
    shade = door == Corridor::Door::Physarum ? 0.6f : 0.0f;
}

Visitor CorridorVisit::leave(Corridor::Door door, const DoorPlace& there) const
{
    return {throughDoor(camera, Corridor::doorPlace(door), there), walker, footsteps, doors[static_cast<std::size_t>(door)]};
}

void CorridorVisit::setReady(Corridor::Door door, bool isReady)
{
    ready[static_cast<std::size_t>(door)] = isReady;
}

bool CorridorVisit::isNear(Corridor::Door door) const
{
    const glm::dvec3 place = camera.floorOffset();
    return glm::distance(glm::dvec2(place.x, place.z), Corridor::before(door)) < 5.0;
}

float CorridorVisit::open(Corridor::Door door) const
{
    return state.open[static_cast<std::size_t>(door)];
}

std::optional<Corridor::Door> CorridorVisit::goal() const
{
    const glm::dvec3 place = camera.floorOffset();
    return Corridor::passed({place.x, place.z});
}

bool CorridorVisit::aimsAtSwitch() const
{
    return Corridor::aimsAt(state.lightSwitch, camera);
}

float CorridorVisit::black() const
{
    return dark;
}

void CorridorVisit::update(const glm::dvec2& look, const Walker::Input& steps, double seconds, CinemaVisit& cinema, Renderer& renderer, Music& music, float volume)
{
    state.time += seconds;
    if (cinema.hasComeBack())
    {
        camera = leavingCurtain(Corridor::farCurtain(), Geometry::Flat, 1.3);
        walker.stand(camera, levelFloor);
    }
    const bool held = cinema.holdsUs();
    const glm::dvec2 turn = held ? glm::dvec2(0.0) : look;
    camera.turn(turn.x, turn.y);
    walker.update(camera, held ? Walker::Input() : steps, levelFloor, seconds);
    const glm::dvec3 place = camera.floorOffset();
    const glm::dvec2 allowed = Corridor::walkable({place.x, place.z}, state.open);
    camera.setFloorPlace(allowed.x, allowed.y);
    for (std::size_t i = 0; i < doors.size(); ++i)
    {
        // Without power they stay shut.
        doors[i].update(cinema.hasPower() && ready[i] && glm::distance(allowed, Corridor::before(static_cast<Corridor::Door>(i))) < 2.6, seconds);
        state.open[i] = doors[i].open();
    }
    const CinemaVisit::Shown shown = cinema.show(Corridor::farCurtain(), camera, seconds);
    state.outage = shown.outage;
    state.curtain = shown.curtain;
    dark = shown.black;
    shade *= std::exp(-3.0f * static_cast<float>(seconds));
    state.switchGlow += ((aimsAtSwitch() ? 1.0f : 0.0f) - state.switchGlow) * (1.0f - std::exp(-14.0f * static_cast<float>(seconds)));
    footsteps.update(walker.motion(), seconds, Ground::Tiles, music, volume);
    renderer.moveHands(walker.motion(), glm::vec2(turn), static_cast<float>(seconds));
}

const Camera& CorridorVisit::view() const
{
    return camera;
}

void CorridorVisit::draw(Renderer& renderer, int width, int height, bool hands)
{
    corridor.draw(camera, state, width, height);
    if (hands)
    {
        renderer.drawHands(camera, std::max(shade, 0.99f * state.outage), width, height);
    }
}

void CorridorVisit::drawFrom(Corridor::Door door, const Camera& eye, const DoorPlace& there, float open, int width, int height)
{
    if (const std::optional<PictureArea> area = gapInPicture(eye, there, open, width, height))
    {
        const OnlyInArea part(*area);
        Corridor::State seen = state;
        seen.open = {};
        seen.curtain.reset();
        seen.outage = 0.0f;
        corridor.draw(throughDoor(eye, there, Corridor::doorPlace(door)), seen, width, height);
    }
}
