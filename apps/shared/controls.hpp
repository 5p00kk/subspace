#pragma once

// Window, mouse and keyboard handling that the programs have in common.

#include "engine/core/gl.hpp"

#include <glm/glm.hpp>

inline bool isMouseCaptured(GLFWwindow* window)
{
    return glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
}

// Hides the cursor and captures the mouse while it steers the camera.
//
// GNOME can leave the last cursor picture on the screen when the mouse is captured. So
// we first switch to an invisible cursor, and capture once the desktop has drawn that.
class MouseCapture
{
public:
    MouseCapture()
    {
        unsigned char pixels[16 * 16 * 4] = {};  // fully transparent
        const GLFWimage image{16, 16, pixels};
        invisible = glfwCreateCursor(&image, 0, 0);
    }

    ~MouseCapture()
    {
        glfwDestroyCursor(invisible);
    }

    MouseCapture(const MouseCapture&) = delete;
    MouseCapture& operator=(const MouseCapture&) = delete;

    void update(GLFWwindow* window, bool steering, double now)
    {
        const double timeToDraw = 0.1;  // seconds
        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
        if (steering != hidden)
        {
            hidden = steering;
            hiddenSince = now;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            glfwSetCursor(window, steering ? invisible : nullptr);
        }
        if (!focused)
        {
            // Start over when we come back from another window.
            hiddenSince = now;
            if (isMouseCaptured(window))
            {
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
        }
        else if (hidden && !isMouseCaptured(window) && now - hiddenSince > timeToDraw)
        {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
    }

private:
    GLFWcursor* invisible = nullptr;
    bool hidden = false;
    double hiddenSince = 0.0;
};

// Switches between a window and the whole screen, and remembers the window's place.
class FullscreenSwitch
{
public:
    void update(GLFWwindow* window, bool wanted)
    {
        if (wanted == active)
        {
            return;
        }
        active = wanted;
        if (!wanted)
        {
            glfwSetWindowMonitor(window, nullptr, x, y, width, height, GLFW_DONT_CARE);
            return;
        }
        glfwGetWindowSize(window, &width, &height);
        if (knowsPosition())
        {
            glfwGetWindowPos(window, &x, &y);
        }

        // Keep the screen's own resolution, so that nothing has to switch modes.
        GLFWmonitor* monitor = knowsPosition() ? findMonitor() : glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
        if (mode != nullptr)
        {
            glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
        }
    }

private:
    // Wayland does not tell programs where their windows are.
    static bool knowsPosition()
    {
        return glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
    }

    // The screen that the middle of the window is on.
    GLFWmonitor* findMonitor() const
    {
        const int middleX = x + width / 2;
        const int middleY = y + height / 2;
        int count = 0;
        GLFWmonitor** monitors = glfwGetMonitors(&count);
        for (int i = 0; i < count; ++i)
        {
            int left, top;
            glfwGetMonitorPos(monitors[i], &left, &top);
            const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
            if (mode != nullptr && middleX >= left && middleX < left + mode->width &&
                middleY >= top && middleY < top + mode->height)
            {
                return monitors[i];
            }
        }
        return glfwGetPrimaryMonitor();
    }

    bool active = false;
    int x = 0;
    int y = 0;
    int width = 1280;
    int height = 720;
};

// +1, 0 or -1 depending on which of the two keys is held.
inline double keyAxis(GLFWwindow* window, int positiveKey, int negativeKey)
{
    const int positive = glfwGetKey(window, positiveKey) == GLFW_PRESS;
    const int negative = glfwGetKey(window, negativeKey) == GLFW_PRESS;
    return static_cast<double>(positive - negative);
}

// The direction the movement keys point in, with length 1, or zero if none is held.
inline glm::dvec3 readMoveKeys(GLFWwindow* window)
{
    const glm::dvec3 direction(keyAxis(window, GLFW_KEY_D, GLFW_KEY_A),
                               keyAxis(window, GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT),
                               keyAxis(window, GLFW_KEY_S, GLFW_KEY_W));

    // Normalise so diagonals are not faster, but never normalise zero.
    return direction == glm::dvec3(0.0) ? direction : glm::normalize(direction);
}

// The same for walking, where up and down are not ours to choose.
inline glm::dvec3 readWalkKeys(GLFWwindow* window)
{
    const glm::dvec3 direction(keyAxis(window, GLFW_KEY_D, GLFW_KEY_A), 0.0,
                               keyAxis(window, GLFW_KEY_S, GLFW_KEY_W));
    return direction == glm::dvec3(0.0) ? direction : glm::normalize(direction);
}

// Turns mouse travel since the previous frame into an angle.
class MouseLook
{
public:
    // Radians: x is yaw (positive left), y is pitch (positive up).
    glm::dvec2 update(GLFWwindow* window)
    {
        const double radiansPerPixel = 0.0022;

        glm::dvec2 position;
        glfwGetCursorPos(window, &position.x, &position.y);

        // Skip the first captured frame: there is no earlier position to compare with.
        const bool captured = isMouseCaptured(window);
        const glm::dvec2 travel = (captured && wasCaptured) ? position - lastPosition
                                                            : glm::dvec2(0.0);
        wasCaptured = captured;
        lastPosition = position;
        return -travel * radiansPerPixel;
    }

private:
    glm::dvec2 lastPosition{0.0};
    bool wasCaptured = false;
};
