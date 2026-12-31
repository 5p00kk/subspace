#include "engine/engine.hpp"
#include "panel.hpp"
#include "scene.hpp"
#include "settings.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>

using namespace engine;

static bool isMouseCaptured(GLFWwindow* window)
{
    return glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
}

// What the key callback can reach.
struct App
{
    Settings settings;
    bool showPanel = true;
    bool steering = false;  // the mouse turns the camera, and its cursor is hidden
    bool takeScreenshot = false;
    bool toggleRecording = false;
    bool jump = false;  // the jump key went down since the last frame
};

// Single key presses. Held movement keys are read in readMoveKeys() instead.
static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app == nullptr || action != GLFW_PRESS || Panel::wantsKeyboard())
    {
        return;
    }

    Settings& settings = app->settings;
    switch (key)
    {
    case GLFW_KEY_G:
        settings.space = static_cast<Space>((static_cast<int>(settings.space) + 1) % spaceCount);
        break;
    case GLFW_KEY_P:
        settings.look = static_cast<Look>((static_cast<int>(settings.look) + 1) % lookCount);
        break;
    case GLFW_KEY_F:
        settings.flyAhead = !settings.flyAhead;
        break;
    case GLFW_KEY_H:
        settings.showHands = !settings.showHands;
        break;
    case GLFW_KEY_M:
        settings.music = !settings.music;
        break;
    case GLFW_KEY_V:
        settings.fly = !settings.fly;
        break;
    case GLFW_KEY_SPACE:
        app->jump = true;
        break;
    case GLFW_KEY_TAB:
        // The menu needs the mouse, and playing needs it captured.
        app->showPanel = !app->showPanel;
        app->steering = !app->showPanel;
        break;
    case GLFW_KEY_F9:
        app->toggleRecording = true;
        break;
    case GLFW_KEY_F11:
        settings.fullscreen = !settings.fullscreen;
        break;
    case GLFW_KEY_F12:
        app->takeScreenshot = true;
        break;
    case GLFW_KEY_ESCAPE:
        // The first press frees the mouse and shows the menu, the second one quits.
        if (app->steering)
        {
            app->showPanel = true;
            app->steering = false;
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

// Clicking the scene, but not the panel, captures the mouse.
static void onMouseButton(GLFWwindow* window, int /*button*/, int action, int /*mods*/)
{
    // The panel's last answer still stands while it is hidden, so check that too.
    App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app == nullptr)
    {
        return;
    }
    const bool onPanel = app->showPanel && Panel::wantsMouse();
    if (action == GLFW_PRESS && !onPanel)
    {
        app->steering = true;
    }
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
static double keyAxis(GLFWwindow* window, int positiveKey, int negativeKey)
{
    const int positive = glfwGetKey(window, positiveKey) == GLFW_PRESS;
    const int negative = glfwGetKey(window, negativeKey) == GLFW_PRESS;
    return static_cast<double>(positive - negative);
}

// The direction the movement keys point in, with length 1, or zero if none is held.
static glm::dvec3 readMoveKeys(GLFWwindow* window)
{
    const glm::dvec3 direction(keyAxis(window, GLFW_KEY_D, GLFW_KEY_A),
                               keyAxis(window, GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT),
                               keyAxis(window, GLFW_KEY_S, GLFW_KEY_W));

    // Normalise so diagonals are not faster, but never normalise zero.
    return direction == glm::dvec3(0.0) ? direction : glm::normalize(direction);
}

// The same for walking, where up and down are not ours to choose.
static glm::dvec3 readWalkKeys(GLFWwindow* window)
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

// Moves the shape smoothly between its two ends, starting from where it is now.
static void sweepShape(Settings& settings, double& phase, double seconds)
{
    float& shape = settings.morph.shape;
    if (!settings.sweepMorph)
    {
        phase = std::acos(std::clamp(static_cast<double>(shape), -1.0, 1.0));
        return;
    }
    phase += 0.35 * seconds;
    shape = static_cast<float>(std::cos(phase));
}

static Camera makeStartCamera(Geometry geometry)
{
    return Camera(geometry, glm::dvec3(0.0, 2.2, 12.0), glm::radians(-8.0));
}

// Except in the simple look, we walk on the dunes.
static GroundShape groundIn(const Settings& settings)
{
    return settings.look == Look::Simple ? GroundShape() : GroundShape(groundHeight);
}

// A red square in the corner of the window. It is not in the video.
static void drawRecordingLight(int width, int height)
{
    const int size = std::max(10, height / 60);
    glEnable(GL_SCISSOR_TEST);
    glScissor(width - 2 * size, height - 2 * size, size, size);
    glClearColor(0.9f, 0.08f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
}

static void run(GLFWwindow* window)
{
    App app;
    Settings& settings = app.settings;
    glfwSetWindowUserPointer(window, &app);

    Renderer renderer(makeScene());
    Panel panel(window);
    Camera camera = makeStartCamera(geometryOf(settings.space));
    FreeCamera freeCamera{glm::dvec3(settings.moments)};
    MouseCapture mouseCapture;
    MouseLook mouseLook;
    FullscreenSwitch fullscreenSwitch;
    Music music;
    Recorder recorder(PROJECT_FOLDER "/recordings",
                      {[&music](const std::string& path)
                       {
                           music.startCapture(path);
                       },
                       [&music]()
                       {
                           music.stopCapture();
                       }});
    Walker walker;
    walker.stand(camera, groundIn(settings));
    double sweepPhase = 0.0;

    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        fullscreenSwitch.update(window, settings.fullscreen);
        mouseCapture.update(window, app.steering, glfwGetTime());

        // Scale movement by elapsed time so speed does not depend on frame rate.
        // The cap prevents a big jump after the program stalls.
        const double now = glfwGetTime();
        const double seconds = std::min(now - lastTime, 0.1);
        lastTime = now;

        if (camera.geometry() != geometryOf(settings.space))
        {
            camera.setGeometry(geometryOf(settings.space));
        }
        sweepShape(settings, sweepPhase, seconds);

        const glm::dvec2 look = mouseLook.update(window);
        const bool typing = Panel::wantsKeyboard();
        const glm::dvec3 direction = typing ? glm::dvec3(0.0) : readMoveKeys(window);
        if (settings.space == Space::Tumble)
        {
            const double speed = 2.0;  // this space is small: about 12 units around
            const double roll = typing ? 0.0 : keyAxis(window, GLFW_KEY_Q, GLFW_KEY_E);
            freeCamera.turn(look.x, look.y, roll * seconds);

            const glm::dvec3 ahead(0.0, 0.0, settings.flyAhead ? -1.0 : 0.0);
            freeCamera.setFlat(settings.flatCopy);
            freeCamera.move((direction + ahead) * speed * seconds, glm::dvec3(settings.moments));
        }
        else
        {
            camera.turn(look.x, look.y);
            if (settings.fly)
            {
                const double speed = 7.0;  // units per second
                walker.fly(camera, direction * speed * seconds);
            }
            else
            {
                Walker::Input input;
                input.direction = typing ? glm::dvec3(0.0) : readWalkKeys(window);
                input.run = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
                input.jump = app.jump;
                walker.update(camera, input, groundIn(settings), seconds);
            }
        }
        app.jump = false;

        Motion motion = walker.motion();
        if (settings.space == Space::Tumble)
        {
            motion = Motion();
            motion.airborne = 0.6f;  // floating
        }
        music.setDark(settings.look == Look::Ugly);
        music.setVolume(settings.music ? settings.musicVolume : 0.0f);
        renderer.moveHands(motion, glm::vec2(look), static_cast<float>(seconds));

        // The framebuffer can be larger than the window on HiDPI screens, and
        // has no size at all while the window is minimised.
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);

        if (settings.space == Space::Tumble)
        {
            renderer.draw(freeCamera, settings, width, height);
        }
        else
        {
            renderer.draw(camera, settings, width, height);
        }

        // Before drawing the panel, so it is not in the picture.
        if (app.takeScreenshot)
        {
            app.takeScreenshot = false;
            std::printf("saved %s\n", saveScreenshot(PROJECT_FOLDER "/screenshots", width, height).c_str());
            std::fflush(stdout);
        }

        if (app.toggleRecording)
        {
            app.toggleRecording = false;
            if (recorder.recording())
            {
                recorder.stop();
            }
            else
            {
                recorder.start(width, height, glfwGetTime());
            }
        }
        recorder.capture(width, height, glfwGetTime());
        if (recorder.recording())
        {
            drawRecordingLight(width, height);
        }

        if (app.showPanel)
        {
            const Panel::Actions actions =
                panel.draw(settings, app.steering, describePlace(freeCamera.place()),
                           recorder.recording(), recorder.status(glfwGetTime()));
            app.takeScreenshot = app.takeScreenshot || actions.screenshot;
            app.toggleRecording = app.toggleRecording || actions.record;
            if (actions.backToStart)
            {
                camera = makeStartCamera(camera.geometry());
                walker.stand(camera, groundIn(settings));
                freeCamera = FreeCamera(glm::dvec3(settings.moments));
            }
        }

        glfwSwapBuffers(window);
    }

    glfwSetWindowUserPointer(window, nullptr);
}

int main()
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
    glfwWindowHint(GLFW_SAMPLES, 4);  // smooth edges in flat and hyperbolic space

    GLFWwindow* window = glfwCreateWindow(1280, 720, "engine", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);  // vsync

    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);

    std::printf("OpenGL %s\nGPU    %s\n",
                reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    std::fflush(stdout);

    int exitCode = 0;
    try
    {
        run(window);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "error: %s\n", error.what());
        exitCode = 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}
