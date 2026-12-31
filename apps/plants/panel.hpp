#pragma once

#include "engine/core/look.hpp"
#include "engine/objects/lsystem.hpp"
#include "plants.hpp"
#include "shared/menu.hpp"

#include <random>
#include <string>
#include <vector>

// Where a tree can stand. All of these are looks of the engine. Mold only grows in the dark.
constexpr engine::Look placeLooks[] = {engine::Look::Lab, engine::Look::Pretty, engine::Look::Jungle};
constexpr int placeCount = 3;

// What the menu can change besides the plant.
struct Settings
{
    int place = 0;  // of a tree, see placeLooks
    Growth growth = Growth::Tree;
    bool music = true;
    float musicVolume = 0.6f;
    bool fullscreen = false;
};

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
    void makeRandom();

private:
    struct Rule
    {
        std::string symbol;
        std::string text;
    };

    void show(const engine::LSystem& system);
    bool drawPlant();
    bool enter();  // takes over what was typed

    Menu menu;
    int randomKind = 0;  // see RandomKind
    std::mt19937 random{std::random_device{}()};
    engine::LSystem system;

    // As typed, which only counts after Enter.
    std::string axiom;
    std::vector<Rule> rules;
    std::string mistake;
};
