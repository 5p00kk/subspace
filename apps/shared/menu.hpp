#pragma once

#include "engine/core/gl.hpp"

// Dear ImGui's life in a window. A program's own panel fills it, see widgets.hpp.
class Menu
{
public:
    // Create this after setting GLFW callbacks: it chains itself onto them.
    explicit Menu(GLFWwindow* window);
    ~Menu();
    Menu(const Menu&) = delete;
    Menu& operator=(const Menu&) = delete;

    // Call before and after the widgets, once per frame. The end draws over the scene.
    void begin(bool mouseCaptured);
    void end();

    // Call instead while the menu is hidden. Clicks and keys would wait for it otherwise, and
    // all happen once it opens.
    static void ignoreInput();

    // True while a click or key press is meant for the menu and not the scene.
    static bool wantsMouse();
    static bool wantsKeyboard();
};
