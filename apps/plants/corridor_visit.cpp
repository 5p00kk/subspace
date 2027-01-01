#include "corridor_visit.hpp"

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
        doors[i].update(cinema.hasPower() && glm::distance(allowed, Corridor::before(static_cast<Corridor::Door>(i))) < 2.6, seconds);
        state.open[i] = doors[i].open();
    }
    const CinemaVisit::Shown shown = cinema.show(Corridor::farCurtain(), camera, seconds);
    state.outage = shown.outage;
    state.curtain = shown.curtain;
    dark = shown.black;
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
        renderer.drawHands(camera, 0.80f + 0.19f * state.outage, width, height);
    }
}
