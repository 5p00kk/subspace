#pragma once

#include "engine/core/gl.hpp"
#include "settings.hpp"

#include <string>

// The on-screen control panel (Dear ImGui).
class Panel
{
public:
    // Create this after setting GLFW callbacks: it chains itself onto them.
    explicit Panel(GLFWwindow* window);
    ~Panel();
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;

    struct Actions
    {
        bool screenshot = false;
        bool record = false;  // start or stop
    };

    // Call once per frame. Edits the settings directly and draws over the scene.
    // "drawingTime" is how long the scene takes, in milliseconds.
    // "place" describes where we are in tumbling space.
    Actions draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& place,
                 bool recording, const std::string& recordingStatus);

    // True while a click or key press is meant for the panel and not the scene.
    static bool wantsMouse();
    static bool wantsKeyboard();
};
