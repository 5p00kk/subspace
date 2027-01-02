#include "engine/engine.hpp"
#include "panel.hpp"
#include "scene.hpp"
#include "settings.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace engine;

// What the callbacks can reach.
struct App
{
    Settings settings;
    Controls controls;
    bool takeScreenshot = false;
    bool toggleRecording = false;
};

// Single key presses. Held movement keys are read in controls.hpp instead.
static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    if (action != GLFW_PRESS || Menu::wantsKeyboard())
    {
        return;
    }
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    Settings& settings = app.settings;
    switch (key)
    {
    case GLFW_KEY_G:
        settings.space = static_cast<Space>((static_cast<int>(settings.space) + 1) % spaceCount);
        break;
    case GLFW_KEY_P:
        settings.look = static_cast<Look>((static_cast<int>(settings.look) + 1) % looksShown);
        break;
    case GLFW_KEY_H:
        settings.showHands = !settings.showHands;
        break;
    case GLFW_KEY_V:
        settings.fly = !settings.fly;
        break;
    case GLFW_KEY_F9:
        app.toggleRecording = true;
        break;
    case GLFW_KEY_F12:
        app.takeScreenshot = true;
        break;
    default:
        app.controls.onKey(window, key, settings);
        break;
    }
}

static void onMouseButton(GLFWwindow* window, int /*button*/, int action, int /*mods*/)
{
    static_cast<App*>(glfwGetWindowUserPointer(window))->controls.onMouseButton(action);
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
    const ComfortFile comfortFile(app.settings.comfort);
    Settings& settings = app.settings;
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);

    Renderer renderer(makeScene());
    Panel panel(window);
    DrawTimer drawTimer;
    ComfortView comfortView;
    Camera camera(geometryOf(settings.space), glm::dvec3(0.0, 2.2, 12.0), glm::radians(-8.0));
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
    walker.stand(camera, groundIn(settings.look));
    double sweepPhase = 0.0;

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        const FrameStart::Input input = frameStart.update(settings, app.controls);
        const double seconds = input.seconds;

        if (camera.geometry() != geometryOf(settings.space))
        {
            camera.setGeometry(geometryOf(settings.space));
        }
        sweepShape(settings, sweepPhase, seconds);

        camera.turn(input.look.x, input.look.y);
        if (settings.fly)
        {
            const double speed = 7.0;  // units per second
            walker.fly(camera, readMoveKeys(window) * speed * seconds);
        }
        else
        {
            Walker::Input steps = readWalkKeys(window, app.controls.jump);
            steps.gait = settings.comfort.gait();
            walker.update(camera, steps, groundIn(settings.look), seconds);
        }
        app.controls.jump = false;

        music.setMood(settings.look == Look::Ugly ? Mood::Gloomy : Mood::Calm);
        music.setVolume(settings.music ? settings.musicVolume : 0.0f);
        renderer.moveHands(walker.motion(), glm::vec2(input.look), static_cast<float>(seconds));

        // The framebuffer can be larger than the window on HiDPI screens, and
        // has no size at all while the window is minimised.
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);

        drawTimer.start();
        renderer.draw(camera, settings, width, height);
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

        comfortView.draw(settings.comfort, camera, true, seconds, width, height);

        if (app.controls.showMenu)
        {
            const Panel::Actions actions =
                panel.draw(settings, app.controls.steering, drawTimer.milliseconds(), recorder.recording(),
                           recorder.status(glfwGetTime()));
            app.takeScreenshot = app.takeScreenshot || actions.screenshot;
            app.toggleRecording = app.toggleRecording || actions.record;
        }
        else
        {
            Menu::ignoreInput();
        }

        glfwSwapBuffers(window);
    }
}

int main()
{
    return runInWindow("hyperspace", run);
}
