#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/rendering/corridor.hpp"
#include "engine/rendering/renderer.hpp"
#include "cinema_visit.hpp"
#include "doorway.hpp"
#include "steps.hpp"
#include "visitor.hpp"

#include <array>
#include <optional>

// Where we start, and the way from one lab to the other. Its light switch is somewhere else each time the program starts, and
// leads to the cinema.
class CorridorVisit
{
public:
    CorridorVisit();

    void comeFrom(engine::Corridor::Door door);  // by the menu

    // On foot. "there" is the same door in the other room.
    void enter(engine::Corridor::Door door, const Visitor& visitor);
    Visitor leave(engine::Corridor::Door door, const engine::DoorPlace& there) const;

    // A door stays shut as long as its room cannot be seen yet.
    void setReady(engine::Corridor::Door door, bool ready);
    bool isNear(engine::Corridor::Door door) const;  // or will be soon
    float open(engine::Corridor::Door door) const;  // from 0 to 1

    std::optional<engine::Corridor::Door> goal() const;  // the door that we have gone through

    void update(const glm::dvec2& look, const engine::Walker::Input& steps, double seconds, CinemaVisit& cinema, engine::Renderer& renderer, engine::Music& music, float volume);
    bool aimsAtSwitch() const;
    float black() const;  // from 0 to 1, how much is lost in the dark
    const engine::Camera& view() const;
    void draw(engine::Renderer& renderer, int width, int height, bool hands = true);

    // What someone in a lab sees of it through the open door. "there" is that door in the lab.
    void drawFrom(engine::Corridor::Door door, const engine::Camera& eye, const engine::DoorPlace& there, float open, int width, int height);

private:
    engine::Corridor corridor;
    engine::Camera camera;
    engine::Walker walker;
    Steps footsteps;
    std::array<AutoDoor, engine::Corridor::doorCount> doors;
    std::array<bool, engine::Corridor::doorCount> ready{};
    engine::Corridor::State state;
    float dark = 0.0f;  // see black()
    float shade = 0.0f;  // on our hands, from 0 to 1
};
