// Walk around a plant that grows from rules.
//
//     ./run-nvidia.sh plants [flat]
//
// The menu shows the keys. Click the scene to look around with the mouse, and press Esc to
// free it.

#include "engine/engine.hpp"
#include "gardener.hpp"
#include "panel.hpp"
#include "plants.hpp"
#include "settings.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <cstring>

using namespace engine;

// What the callbacks can reach.
struct App
{
    Settings settings;
    Controls controls;
    bool makeRandom = false;  // the key for a random plant went down since the last frame
};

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
    case GLFW_KEY_R:
        app.makeRandom = true;
        break;
    case GLFW_KEY_P:
        if (settings.growth == Growth::Tree)
        {
            settings.choosePlace((settings.place + 1) % placeCount);
        }
        break;
    case GLFW_KEY_H:
        if (settings.growth == Growth::Tree)
        {
            settings.chooseSpace(settings.space == Space::Flat ? Space::Hyperbolic : Space::Flat);
        }
        break;
    case GLFW_KEY_G:
        settings.growth = settings.growth == Growth::Tree ? Growth::Mold : Growth::Tree;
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

static Mood moodOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Mood::Synthetic;
    case Look::Jungle:
        return Mood::Rainy;
    case Look::Dark:
        return Mood::Gloomy;
    default:
        return Mood::Calm;
    }
}

static void run(GLFWwindow* window, const LSystem& start)
{
    App app;
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);

    RenderSettings picture;
    picture.look = placeLooks[app.settings.place];
    Renderer renderer(makePlantScene(start, picture.look));
    Gardener gardener(start);
    Panel panel(window, start);
    DrawTimer drawTimer;
    Music music;
    Camera camera(Geometry::Flat, {0.0, 0.0, 7.0}, 0.0);
    Walker walker;
    walker.stand(camera, groundIn(picture.look));

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);

        if (app.makeRandom)
        {
            app.makeRandom = false;
            panel.makeRandom(app.settings);
            gardener.plant(panel.plant());
        }
        gardener.update(app.settings, input.seconds, renderer, picture);
        if (camera.geometry() != geometryOf(picture.space))
        {
            camera.setGeometry(geometryOf(picture.space));
        }
        music.setMood(moodOf(picture.look));
        music.setVolume(app.settings.music ? app.settings.musicVolume : 0.0f);

        camera.turn(input.look.x, input.look.y);
        walker.update(camera, readWalkKeys(window, app.controls.jump), groundIn(picture.look), input.seconds);
        app.controls.jump = false;
        renderer.moveHands(walker.motion(), glm::vec2(input.look), static_cast<float>(input.seconds));

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        drawTimer.start();
        renderer.draw(camera, picture, std::max(width, 1), std::max(height, 1));
        drawTimer.stop();
        if (app.controls.showMenu && panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(),
                                                gardener.message(), gardener.failed()))
        {
            gardener.plant(panel.plant());
        }
        glfwSwapBuffers(window);
    }
}

int main(int argumentCount, char** arguments)
{
    const bool flat = argumentCount > 1 && std::strcmp(arguments[1], "flat") == 0;
    return runInWindow("plants", [flat](GLFWwindow* window)
    {
        run(window, flat ? flatPlant() : roundPlant());
    });
}
