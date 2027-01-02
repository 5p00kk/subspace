#include "physarum_visit.hpp"

#include "engine/objects/terminal.hpp"

#include <algorithm>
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
    screenLock.drop();
    door = AutoDoor();
    walker.stand(camera, levelFloor);
}

void PhysarumVisit::enter(const Visitor& visitor)
{
    camera = visitor.camera;
    walker = visitor.walker;
    footsteps = visitor.footsteps;
    door = visitor.door;
    fullView = FullView();
    screenLock.drop();
    aiming = false;
    darkness = 0.0f;  // it was bright out there
}

Visitor PhysarumVisit::leave(const DoorPlace& there) const
{
    return {throughDoor(camera, PhysarumLab::doorPlace(), there), walker, footsteps, door};
}

float PhysarumVisit::doorOpen() const
{
    return door.open();
}

void PhysarumVisit::updateFromOutside(double seconds)
{
    computer.update(std::nullopt, seconds);
}

void PhysarumVisit::drawFrom(const Camera& eye, const DoorPlace& there, float open, int width, int height)
{
    if (const std::optional<PictureArea> area = gapInPicture(eye, there, open, width, height))
    {
        const OnlyInArea part(*area);
        room.draw(throughDoor(eye, there, PhysarumLab::doorPlace()), mold.picture(), computer.color(), computer.picture(), width, height);
    }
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

bool PhysarumVisit::aimsAtRadio() const
{
    return onRadio;
}

std::optional<Look> PhysarumVisit::station() const
{
    return radio.station();
}

void PhysarumVisit::switchRadioOff()
{
    radio.switchOff();
    onRadio = false;
    radioGlow = 0.0f;
    room.setRadio(radio.name(), radioGlow);
}

bool PhysarumVisit::isOn() const
{
    return power >= 1.0f;
}

void PhysarumVisit::switchOff()
{
    power = 0.0f;
    room.setPower(power);
    computer.switchOff();
}

void PhysarumVisit::stopFilm()
{
    computer.stopFilm();
}

std::optional<PhysarumComputer::Film> PhysarumVisit::takeFilm()
{
    return computer.takeFilm();
}

void PhysarumVisit::startOrStopFilm()
{
    if (isOn())
    {
        computer.startOrStopFilm();
    }
}

void PhysarumVisit::update(const Input& input, double aspect, double seconds, Renderer& renderer, Music& music, float volume)
{
    // The computer does nothing until it has started.
    if (input.leftSnap && isOn())
    {
        computer.startOrPause();
    }
    else if (input.rightSnap && isOn())
    {
        computer.restart();
    }

    held = input.held;
    if (input.tune != 0 || (input.lock && onRadio))
    {
        if (input.tune != 0)
        {
            radio.tune(input.tune);
        }
        else
        {
            radio.switchOnOrOff();
        }
        music.playSwitch(0.5f * volume);
    }
    else if (input.unlock)
    {
        fullView.leave();
        screenLock.leave();
    }
    else if (input.lock && !isLocked())
    {
        if ((fullView.isFree() && isOn() && looksAtTerminal(camera, PhysarumLab::computer())) || !screenLock.isFree())
        {
            screenLock.enter(camera, PhysarumLab::computer());
        }
        else
        {
            fullView.enter(camera, bigScreen);
        }
    }

    const bool free = fullView.isFree() && screenLock.isFree();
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
        screenLock.update(camera, input.look, aspect, seconds);
    }

    const std::optional<glm::vec2> aim = free && isOn() ? aimAtTerminal(camera, PhysarumLab::computer()) : screenLock.pointer();
    aiming = screenLock.isInside() || (aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f);
    const bool near = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f;
    const float timeToStart = 0.9f;  // seconds
    power = std::min(power + static_cast<float>(std::min(seconds, 0.05)) / timeToStart, 1.0f);
    room.setPower(power);
    room.setNearScreen(screenLock.share());
    computer.update(aim, seconds, screenLock.isInside());

    onRadio = free && !held && camera.looksAt(glm::dvec4(PhysarumLab::radio(), 1.0), 0.25, 3.0);
    radioGlow += ((onRadio ? 1.0f : 0.0f) - radioGlow) * (1.0f - std::exp(-9.0f * static_cast<float>(seconds)));
    room.setRadio(radio.name(), radioGlow);

    motion.lowered = near || onRadio || !free ? 1.0f : 0.0f;
    renderer.moveHands(motion, glm::vec2(free ? input.look : glm::dvec2(0.0)), static_cast<float>(seconds));

    // Most of the light comes from the mold.
    const float wanted = computer.waits() ? 0.92f : 0.60f;
    darkness += (wanted - darkness) * (1.0f - std::exp(-3.0f * static_cast<float>(seconds)));
}

void PhysarumVisit::draw(Renderer& renderer, int width, int height, bool hands)
{
    room.draw(camera, mold.picture(), computer.color(), computer.picture(), width, height, fullView.share(), door.open(), door.open() > 0.0f);
    if (hands && (std::max(fullView.share(), screenLock.share()) < 0.5f || held))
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

bool PhysarumVisit::isLocked() const
{
    return fullView.isInside() || screenLock.isInside();
}

bool PhysarumVisit::usesKeyboard() const
{
    return screenLock.isInside();
}

void PhysarumVisit::onKey(int key, int mods)
{
    screenLock.hidePointer();
    computer.onKey(key, mods);
}

bool PhysarumVisit::watches() const
{
    return !fullView.isFree() || !screenLock.isFree();
}
