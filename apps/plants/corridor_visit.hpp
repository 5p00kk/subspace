#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/rendering/corridor.hpp"
#include "engine/rendering/renderer.hpp"
#include "doorway.hpp"
#include "steps.hpp"

#include <array>
#include <optional>

// Where we start, and the way from one lab to the other.
class CorridorVisit
{
public:
    CorridorVisit();

    void comeFrom(engine::Corridor::Door door);
    std::optional<engine::Corridor::Door> goal() const;  // the door that we have gone through

    void update(const glm::dvec2& look, const engine::Walker::Input& steps, double seconds, engine::Renderer& renderer, engine::Music& music, float volume);
    void draw(engine::Renderer& renderer, int width, int height);

private:
    engine::Corridor::Openings openings() const;

    engine::Corridor corridor;
    engine::Camera camera;
    engine::Walker walker;
    Steps footsteps;
    std::array<AutoDoor, engine::Corridor::doorCount> doors;
    double time = 0.0;  // seconds
};
