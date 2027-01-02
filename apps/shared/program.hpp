#pragma once

#include "engine/core/gl.hpp"
#include "shared/comfort.hpp"
#include "shared/controls.hpp"
#include "shared/frame_clock.hpp"

#include <functional>

// Opens a window with OpenGL and runs a program in it. Errors end it with a message. Returns
// the exit code for main().
int runInWindow(const char* title, const std::function<void(GLFWwindow*)>& run);

// Settings that every program has.
struct CommonSettings
{
    bool music = true;
    float musicVolume = 0.6f;
    bool fullscreen = false;
    Comfort comfort;
};

// What the keys and the mouse have asked for. The same in every program: Tab, Esc, Space, M,
// F11, and clicking the scene.
struct Controls
{
    bool showMenu = true;
    bool steering = false;  // the mouse turns the camera, and its cursor is hidden
    bool jump = false;      // the jump key went down since the last frame

    void onKey(GLFWwindow* window, int key, CommonSettings& settings);
    void onMouseButton(int action);
    void showOrHideMenu();
};

// Everything that is done in the same way once per frame, before a program moves its camera. This also calls glfwPollEvents().
class FrameStart
{
public:
    explicit FrameStart(GLFWwindow* window);

    struct Input
    {
        double seconds = 0.0;  // since the last frame, see FrameClock
        glm::dvec2 look{0.0};  // how far the mouse turned us, in radians: left and up
    };
    Input update(const CommonSettings& settings, const Controls& controls);

private:
    // Never more than 60 pictures per second, also where the desktop ignores vsync.
    void waitForTurn();

    GLFWwindow* window;
    MouseCapture mouseCapture;
    MouseLook mouseLook;
    FullscreenSwitch fullscreenSwitch;
    FrameClock clock;
    double nextTurn = 0.0;  // when the next picture may begin
};
