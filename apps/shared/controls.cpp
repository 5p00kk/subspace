#include "shared/controls.hpp"

#include "shared/menu.hpp"

static bool isMouseCaptured(GLFWwindow* window)
{
    return glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
}

MouseCapture::MouseCapture()
{
    unsigned char pixels[16 * 16 * 4] = {};  // fully transparent
    const GLFWimage image{16, 16, pixels};
    invisible = glfwCreateCursor(&image, 0, 0);
}

MouseCapture::~MouseCapture()
{
    glfwDestroyCursor(invisible);
}

void MouseCapture::update(GLFWwindow* window, bool steering, double now)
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

// Wayland does not tell programs where their windows are.
static bool knowsPosition()
{
    return glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
}

void FullscreenSwitch::update(GLFWwindow* window, bool wanted)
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

GLFWmonitor* FullscreenSwitch::findMonitor() const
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

glm::dvec2 MouseLook::update(GLFWwindow* window)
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

// +1, 0 or -1 depending on which of the two keys is held.
static double keyAxis(GLFWwindow* window, int positiveKey, int negativeKey)
{
    const int positive = glfwGetKey(window, positiveKey) == GLFW_PRESS;
    const int negative = glfwGetKey(window, negativeKey) == GLFW_PRESS;
    return static_cast<double>(positive - negative);
}

// Typing in the menu must not move us, and diagonals are not faster.
static glm::dvec3 asDirection(const glm::dvec3& keys)
{
    return Menu::wantsKeyboard() || keys == glm::dvec3(0.0) ? glm::dvec3(0.0) : glm::normalize(keys);
}

glm::dvec3 readMoveKeys(GLFWwindow* window)
{
    return asDirection({keyAxis(window, GLFW_KEY_D, GLFW_KEY_A), keyAxis(window, GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT),
                        keyAxis(window, GLFW_KEY_S, GLFW_KEY_W)});
}

engine::Walker::Input readWalkKeys(GLFWwindow* window, bool jump)
{
    engine::Walker::Input input;
    input.direction =
        asDirection({keyAxis(window, GLFW_KEY_D, GLFW_KEY_A), 0.0, keyAxis(window, GLFW_KEY_S, GLFW_KEY_W)});
    input.run = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    input.jump = jump;
    return input;
}
