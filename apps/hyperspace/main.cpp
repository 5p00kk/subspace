#include "engine/engine.hpp"
#include "panel.hpp"
#include "scene.hpp"
#include "settings.hpp"
#include "shared/controls.hpp"
#include "shared/draw_timer.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>

using namespace engine;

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
    if (app == nullptr || action != GLFW_PRESS || Menu::wantsKeyboard())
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
        settings.look = static_cast<Look>((static_cast<int>(settings.look) + 1) % looksShown);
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
    const bool onPanel = app->showPanel && Menu::wantsMouse();
    if (action == GLFW_PRESS && !onPanel)
    {
        app->steering = true;
    }
}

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
    DrawTimer drawTimer;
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
        const bool typing = Menu::wantsKeyboard();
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
        music.setMood(settings.look == Look::Ugly ? Mood::Gloomy : Mood::Calm);
        music.setVolume(settings.music ? settings.musicVolume : 0.0f);
        renderer.moveHands(motion, glm::vec2(look), static_cast<float>(seconds));

        // The framebuffer can be larger than the window on HiDPI screens, and
        // has no size at all while the window is minimised.
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);

        drawTimer.start();
        if (settings.space == Space::Tumble)
        {
            renderer.draw(freeCamera, settings, width, height);
        }
        else
        {
            renderer.draw(camera, settings, width, height);
        }
        drawTimer.stop();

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
                panel.draw(settings, app.steering, drawTimer.milliseconds(), describePlace(freeCamera.place()),
                           recorder.recording(), recorder.status(glfwGetTime()));
            app.takeScreenshot = app.takeScreenshot || actions.screenshot;
            app.toggleRecording = app.toggleRecording || actions.record;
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

    GLFWwindow* window = glfwCreateWindow(1280, 720, "hyperspace", nullptr, nullptr);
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
