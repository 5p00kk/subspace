#pragma once

#include "design.hpp"
#include "settings.hpp"
#include "shared/menu.hpp"

#include <string>

// The menu, with everything there is to change.
class Panel
{
public:
    // Create this after setting GLFW callbacks: it chains itself onto them. Keeps a reference
    // to "design".
    Panel(GLFWwindow* window, Design& design);

    // Call once per frame. Returns true if the plant should grow anew. "message" says how the
    // last plant turned out, and "failed" that it could not grow.
    bool draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& message, bool failed);

    void nextTab();

private:
    bool drawWorld(Settings& settings, const std::string& message, bool failed);
    bool drawPlant(Settings& settings);
    bool drawVariation();

    Menu menu;
    Design& design;
    int tab = 0;
};
