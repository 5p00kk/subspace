#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/walker.hpp"

#include <glm/glm.hpp>

// Hides the cursor and captures the mouse while it steers the camera.
//
// GNOME can leave the last cursor picture on the screen when the mouse is captured. So
// we first switch to an invisible cursor, and capture once the desktop has drawn that.
class MouseCapture
{
public:
    MouseCapture();
    ~MouseCapture();
    MouseCapture(const MouseCapture&) = delete;
    MouseCapture& operator=(const MouseCapture&) = delete;

    void update(GLFWwindow* window, bool steering, double now);

private:
    GLFWcursor* invisible = nullptr;
    bool hidden = false;
    double hiddenSince = 0.0;
};

// Switches between a window and the whole screen, and remembers the window's place.
class FullscreenSwitch
{
public:
    void update(GLFWwindow* window, bool wanted);

private:
    // The screen that the middle of the window is on.
    GLFWmonitor* findMonitor() const;

    bool active = false;
    int x = 0;
    int y = 0;
    int width = 1280;
    int height = 720;
};

// Turns mouse travel since the previous frame into an angle.
class MouseLook
{
public:
    // Radians: x is yaw (positive left), y is pitch (positive up).
    glm::dvec2 update(GLFWwindow* window);

private:
    glm::dvec2 lastPosition{0.0};
    bool wasCaptured = false;
};

// The direction the movement keys point in, with length 1, or zero if none is held. Zero as
// well while typing in the menu.
glm::dvec3 readMoveKeys(GLFWwindow* window);

// The same for walking, where up and down are not ours to choose.
engine::Walker::Input readWalkKeys(GLFWwindow* window, bool jump);
