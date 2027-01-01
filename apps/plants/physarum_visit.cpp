#include "physarum_visit.hpp"

#include "engine/objects/terminal.hpp"

#include <cmath>
#include <optional>

using namespace engine;

static const GroundShape levelFloor;
static const FlatScreen bigScreen{PhysarumLab::screenMiddle, PhysarumLab::screenHalf};

PhysarumVisit::PhysarumVisit()
    : camera(PhysarumLab::entering())
{
    enter();
}

void PhysarumVisit::enter()
{
    camera = PhysarumLab::entering();
    fullView = FullView();
    walker.stand(camera, levelFloor);
}

bool PhysarumVisit::wantsToLeave() const
{
    const glm::dvec3 place = camera.floorOffset();
    return PhysarumLab::isThroughDoor({place.x, place.z});
}

bool PhysarumVisit::aims() const
{
    return aiming;
}

void PhysarumVisit::onMouseButton(bool down)
{
    computer.onMouseButton(down);
}

void PhysarumVisit::leave()
{
    computer.stopFilm();
}

std::optional<PhysarumComputer::Film> PhysarumVisit::takeFilm()
{
    return computer.takeFilm();
}

void PhysarumVisit::startOrStopFilm()
{
    computer.startOrStopFilm();
}

void PhysarumVisit::update(const Input& input, double aspect, double seconds, Renderer& renderer, Music& music, float volume)
{
    if (input.leftSnap)
    {
        computer.startOrPause();
    }
    else if (input.rightSnap)
    {
        computer.restart();
    }

    held = input.held;
    if ((input.lock && fullView.isInside()) || input.steps.direction != glm::dvec3(0.0))
    {
        fullView.leave();
    }
    else if (input.lock)
    {
        fullView.enter(camera, bigScreen);
    }

    const bool free = fullView.isFree();
    Motion motion;  // none, as long as we glide
    if (free)
    {
        camera.turn(input.look.x, input.look.y);
        walker.update(camera, input.steps, levelFloor, seconds);
        const glm::dvec3 place = camera.floorOffset();
        const glm::dvec2 allowed = PhysarumLab::walkable({place.x, place.z}, door.open());
        door.update(PhysarumLab::isNearDoor(allowed), seconds);
        camera.setFloorPlace(allowed.x, allowed.y);
        motion = walker.motion();
        footsteps.update(motion, seconds, Ground::Tiles, music, volume);
    }
    else
    {
        fullView.update(camera, aspect, seconds);
    }

    const std::optional<glm::vec2> aim = free ? aimAtTerminal(camera, PhysarumLab::computer()) : std::nullopt;
    aiming = aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f;
    const bool near = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f;
    computer.update(aim, seconds);

    motion.lowered = near || !free ? 1.0f : 0.0f;
    renderer.moveHands(motion, glm::vec2(free ? input.look : glm::dvec2(0.0)), static_cast<float>(seconds));

    // Most of the light comes from the mold.
    const float wanted = computer.waits() ? 0.92f : 0.60f;
    darkness += (wanted - darkness) * (1.0f - std::exp(-3.0f * static_cast<float>(seconds)));
}

void PhysarumVisit::draw(Renderer& renderer, int width, int height, bool hands)
{
    room.draw(camera, mold.picture(), computer.color(), computer.picture(), width, height, fullView.share(), door.open());
    if (hands && (fullView.share() < 0.5f || held))
    {
        renderer.drawHands(camera, darkness, width, height);
    }
}

bool PhysarumVisit::aimsAtMold() const
{
    return !computer.waits() && (fullView.isInside() || FullView::looksAt(camera, bigScreen));
}

Picture PhysarumVisit::photoOfMold()
{
    return computer.photo();
}

PhotoNotes PhysarumVisit::notes() const
{
    return computer.notes();
}

const Camera& PhysarumVisit::view() const
{
    return camera;
}

bool PhysarumVisit::watches() const
{
    return !fullView.isFree();
}
