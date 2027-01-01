#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/physarum.hpp"
#include "shared/tube_screen.hpp"

#include <glm/glm.hpp>

#include <optional>

// What the computer beside the slime mold shows: the mold itself, and how to control it.
class Computer
{
public:
    // Keeps a reference to "growth".
    explicit Computer(engine::PhysarumGrowth& growth);

    // Once per frame. "mold" is a picture of it, from the lowest row up. "pointer" is where we look, from (0, 0) at the
    // upper left to (1, 1), if we are near.
    void draw(GLuint mold, const std::optional<glm::vec2>& pointer, double seconds);

    GLuint picture() const;
    void onMouseButton(bool down);

    void restart();

private:
    engine::PhysarumGrowth& growth;
    engine::PhysarumRules rules;
    bool paused = false;
    TubeScreen tube;
};
