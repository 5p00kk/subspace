#include "shared/program.hpp"

#include "shared/menu.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <thread>

int runInWindow(const char* title, const std::function<void(GLFWwindow*)>& run)
{
    glfwSetErrorCallback(
        [](int code, const char* message)
        {
            std::fprintf(stderr, "GLFW error %d: %s\n", code, message);
        });
    if (!glfwInit())
    {
        return 1;
    }

    // Ask for modern OpenGL: 3.3 core, no legacy fixed-function pipeline.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);  // smooth edges
    GLFWwindow* window = glfwCreateWindow(1280, 720, title, nullptr, nullptr);
    int exitCode = 1;
    if (window != nullptr)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);  // vsync
        std::printf("OpenGL %s\nGPU    %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                    reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        std::fflush(stdout);
        try
        {
            run(window);
            exitCode = 0;
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "error: %s\n", error.what());
        }
        glfwDestroyWindow(window);
    }
    glfwTerminate();
    return exitCode;
}

void Controls::onKey(GLFWwindow* window, int key, CommonSettings& settings)
{
    switch (key)
    {
    case GLFW_KEY_SPACE:
        jump = true;
        break;
    case GLFW_KEY_M:
        settings.music = !settings.music;
        break;
    case GLFW_KEY_F11:
        settings.fullscreen = !settings.fullscreen;
        break;
    case GLFW_KEY_TAB:
        showOrHideMenu();
        break;
    case GLFW_KEY_ESCAPE:
        // The first press frees the mouse and shows the menu, the second one quits.
        if (steering)
        {
            showMenu = true;
            steering = false;
        }
        else
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        break;
    default:
        break;
    }
}

void Controls::showOrHideMenu()
{
    // The menu needs the mouse, and walking needs it captured.
    showMenu = !showMenu;
    steering = !showMenu;
}

void Controls::onMouseButton(int action)
{
    // The menu's last answer still stands while it is hidden, so check that too.
    const bool onMenu = showMenu && Menu::wantsMouse();
    if (action == GLFW_PRESS && !onMenu)
    {
        steering = true;
    }
}

FrameStart::FrameStart(GLFWwindow* ownWindow)
    : window(ownWindow),
      clock(glfwGetTime())
{
}

void FrameStart::waitForTurn()
{
    // Where vsync works the screen makes us wait anyway. Where it does not, this is as close as we get to its pace: any faster, and
    // some pictures would never be seen.
    const double shortest = 1.0 / 60.0;
    nextTurn = std::max(nextTurn + shortest, glfwGetTime());
    const double early = 0.001;  // sleeping is not exact
    const double left = nextTurn - glfwGetTime();
    if (left > early)
    {
        std::this_thread::sleep_for(std::chrono::duration<double>(left - early));
    }
    while (glfwGetTime() < nextTurn)
    {
        std::this_thread::yield();
    }
}

FrameStart::Input FrameStart::update(const CommonSettings& settings, const Controls& controls)
{
    fullscreenSwitch.update(window, settings.fullscreen);
    waitForTurn();

    // Only after the wait, so that the picture follows the mouse as closely as it can.
    glfwPollEvents();
    const double now = glfwGetTime();
    mouseCapture.update(window, controls.steering, now);

    // Movement is scaled by this, so that speed does not depend on the frame rate.
    Input input;
    input.seconds = clock.step(now);
    input.look = static_cast<double>(settings.comfort.turning) * mouseLook.update(window);
    return input;
}
