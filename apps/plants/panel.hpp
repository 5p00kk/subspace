#pragma once

#include "engine/objects/lsystem.hpp"
#include "plants.hpp"
#include "settings.hpp"
#include "shared/menu.hpp"

#include <random>
#include <string>
#include <vector>

// The menu, where the rules of the plant are written.
class Panel
{
public:
    // Create this after setting GLFW callbacks: it chains itself onto them.
    Panel(GLFWwindow* window, const engine::LSystem& start);

    // Call once per frame. Returns true if plant() has changed. "message" says how the last
    // plant turned out, and "failed" that it could not grow.
    bool draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& message, bool failed);

    const engine::LSystem& plant() const;

    // Changes plant() to one with made-up rules.
    void makeRandom(Settings& settings);

private:
    struct Rule
    {
        std::string symbol;
        std::string text;
    };

    void show(const engine::LSystem& system);
    void start(const engine::LSystem& system, Settings& settings);  // show it at a size that fits
    bool drawPlant(Settings& settings);
    bool drawVariation();
    bool enter(Settings& settings);  // takes over what was typed

    Menu menu;
    RandomKind randomKind = RandomKind::Balanced;
    std::mt19937 random{std::random_device{}()};
    engine::LSystem system;
    bool stochastic = false;
    engine::Variation variation{0.15f, 6.0f, 1};  // used if stochastic; kept from plant to plant

    // As typed, which only counts after Enter.
    std::string axiom;
    std::vector<Rule> rules;
    std::string mistake;
};
