#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "shared/tube_screen.hpp"

#include <glm/glm.hpp>

#include <cstddef>
#include <optional>

// What the computer beside the slime mold shows: the mold itself, and how to control it.
class Computer
{
public:
    // Keeps a reference to "mold".
    explicit Computer(engine::Physarum& mold);

    // Once per frame. Lets the mold grow. "pointer" is where we look, from (0, 0) at the upper left to (1, 1), if we
    // are near.
    void update(const std::optional<glm::vec2>& pointer, double seconds);

    GLuint picture() const;
    void onMouseButton(bool down);

    void restart();
    const engine::MoldColor& color() const;

private:
    enum class Page
    {
        Presets,
        Rules,
        More  // rules that matter less, or are harder to understand
    };
    void draw(const std::optional<glm::vec2>& pointer, double seconds);
    void drawPresets();
    void drawRules();
    void drawMore();
    void changeRules();
    void drawMold(float high) const;
    void choose(std::size_t number);
    void drawGrowthButtons();

    engine::Physarum& mold;
    engine::PhysarumRules rules;
    std::optional<std::size_t> preset;  // unless a rule was changed since
    std::size_t colorNumber = 0;
    Page page = Page::Presets;
    float millions = 0.0f;  // of cells
    float speed = 120.0f;  // steps per second
    bool paused = false;
    bool hurry = false;  // it grows as fast as it can, and the room moves less smoothly
    TubeScreen tube;
};
