#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/rendering/corridor.hpp"
#include "engine/rendering/renderer.hpp"
#include "cinema_visit.hpp"
#include "doorway.hpp"
#include "steps.hpp"

#include <array>
#include <optional>

// Where we start, and the way from one lab to the other. Its light switch is somewhere else each time the program starts, and
// leads to the cinema.
class CorridorVisit
{
public:
    CorridorVisit();

    void comeFrom(engine::Corridor::Door door);
    std::optional<engine::Corridor::Door> goal() const;  // the door that we have gone through

    void update(const glm::dvec2& look, const engine::Walker::Input& steps, double seconds, CinemaVisit& cinema, engine::Renderer& renderer, engine::Music& music, float volume);
    bool aimsAtSwitch() const;
    float black() const;  // from 0 to 1, how much is lost in the dark
    const engine::Camera& view() const;
    void draw(engine::Renderer& renderer, int width, int height, bool hands = true);

private:
    engine::Corridor corridor;
    engine::Camera camera;
    engine::Walker walker;
    Steps footsteps;
    std::array<AutoDoor, engine::Corridor::doorCount> doors;
    engine::Corridor::State state;
    float dark = 0.0f;  // see black()
};
