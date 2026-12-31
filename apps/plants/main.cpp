// Walk around a plant that grows from rules.
//
//     ./run-nvidia.sh plants [flat]
//
// The menu shows the keys. Click the scene to look around with the mouse, and press Esc to
// free it.

#include "engine/engine.hpp"
#include "panel.hpp"
#include "plants.hpp"
#include "shared/controls.hpp"
#include "shared/draw_timer.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <future>
#include <string>

using namespace engine;

// What the callbacks can reach.
struct App
{
    Settings settings;
    bool showPanel = true;
    bool steering = false;  // the mouse turns the camera, and its cursor is hidden
    bool jump = false;  // the jump key went down since the last frame
    bool makeRandom = false;  // the same for the random plant key
};

// Grows plants on another thread, so that walking stays smooth, and then puts them in the
// scene. If the wishes change faster than plants grow, only the latest one counts.
class Gardener
{
public:
    void plant(const LSystem& system, Growth growth)
    {
        wish = system;
        wishedGrowth = growth;
        waiting = true;
    }

    // Call once per frame. Returns true if a new plant is there: a tree on the ground of
    // "treeLook", or mold.
    bool update(Renderer& renderer, Look treeLook)
    {
        bool arrived = false;
        if (growing.valid() && growing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            try
            {
                std::vector<TreeModel> models;
                models.push_back(growing.get());
                broken = false;

                // Did we want something else in the meantime?
                if (growingNow == wishedGrowth)
                {
                    const TreeModel& model = models.front();
                    text = growingNow == Growth::Mold
                               ? std::to_string(model.mold.berries.size()) + " berries"
                               : std::to_string(model.mesh.vertices.size() / 3) + " triangles";
                    renderer.setTrees(plantPlaces(growingNow == Growth::Mold ? Look::Dark : treeLook), std::move(models));
                    arrived = true;
                }
            }
            catch (const std::exception& error)
            {
                // The old plant stays.
                text = std::string("This does not grow: ") + error.what();
                broken = true;
            }
        }
        if (waiting && !growing.valid())
        {
            waiting = false;
            growingNow = wishedGrowth;
            growing = std::async(std::launch::async, grow, wish, wishedGrowth);
        }
        return arrived;
    }

    const std::string& message() const
    {
        return text;
    }

    bool failed() const
    {
        return broken;
    }

private:
    LSystem wish;
    Growth wishedGrowth = Growth::Tree;
    Growth growingNow = Growth::Tree;
    bool waiting = false;
    std::future<TreeModel> growing;
    std::string text;
    bool broken = false;
};

static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app == nullptr || action != GLFW_PRESS || Menu::wantsKeyboard())
    {
        return;
    }
    switch (key)
    {
    case GLFW_KEY_SPACE:
        app->jump = true;
        break;
    case GLFW_KEY_R:
        app->makeRandom = true;
        break;
    case GLFW_KEY_P:
        if (app->settings.growth == Growth::Tree)
        {
            app->settings.place = (app->settings.place + 1) % placeCount;
        }
        break;
    case GLFW_KEY_G:
        app->settings.growth = app->settings.growth == Growth::Tree ? Growth::Mold : Growth::Tree;
        break;
    case GLFW_KEY_M:
        app->settings.music = !app->settings.music;
        break;
    case GLFW_KEY_F11:
        app->settings.fullscreen = !app->settings.fullscreen;
        break;
    case GLFW_KEY_TAB:
        // The menu needs the mouse, and walking needs it captured.
        app->showPanel = !app->showPanel;
        app->steering = !app->showPanel;
        break;
    case GLFW_KEY_ESCAPE:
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

static void onMouseButton(GLFWwindow* window, int /*button*/, int action, int /*mods*/)
{
    App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app == nullptr)
    {
        return;
    }
    // The menu's last answer still stands while it is hidden, so check that too.
    const bool onPanel = app->showPanel && Menu::wantsMouse();
    if (action == GLFW_PRESS && !onPanel)
    {
        app->steering = true;
    }
}

// The lab and the dark have a level floor.
static GroundShape groundIn(Look look)
{
    return look == Look::Lab || look == Look::Dark ? GroundShape() : GroundShape(groundHeight);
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

static void run(GLFWwindow* window, const LSystem& system)
{
    App app;
    glfwSetWindowUserPointer(window, &app);

    RenderSettings settings;
    settings.space = Space::Flat;
    settings.look = placeLooks[app.settings.place];

    Renderer renderer(makePlantScene(system, settings.look));
    Panel panel(window, system);
    Gardener gardener;
    DrawTimer drawTimer;
    Camera camera(Geometry::Flat, {0.0, 0.0, 7.0}, 0.0);
    Walker walker;
    walker.stand(camera, groundIn(settings.look));
    MouseCapture mouseCapture;
    MouseLook mouseLook;
    FullscreenSwitch fullscreenSwitch;
    Music music;

    Growth growth = app.settings.growth;
    double brightening = 0.0;  // from 0 to 1, after entering the dark
    bool moldIsThere = false;
    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        fullscreenSwitch.update(window, app.settings.fullscreen);
        mouseCapture.update(window, app.steering, glfwGetTime());

        const double now = glfwGetTime();
        const double seconds = std::min(now - lastTime, 0.1);
        lastTime = now;

        if (app.settings.growth != growth)
        {
            growth = app.settings.growth;
            gardener.plant(panel.plant(), growth);
            if (growth == Growth::Mold)
            {
                // Total darkness, until the mold is there and slowly begins to glow.
                settings.look = Look::Dark;
                renderer.setTrees({});
                brightening = 0.0;
                moldIsThere = false;
            }
        }
        if (settings.look == Look::Dark)
        {
            brightening = std::min(brightening + (moldIsThere ? seconds / 9.0 : 0.0), 1.0);
            settings.moldGlow = static_cast<float>(brightening * brightening * (3.0 - 2.0 * brightening));
        }
        else if (const Look wanted = placeLooks[app.settings.place]; growth == Growth::Tree && wanted != settings.look)
        {
            settings.look = wanted;
            renderer.setTrees(plantPlaces(wanted));
        }
        music.setMood(moodOf(settings.look));

        const glm::dvec2 look = mouseLook.update(window);
        camera.turn(look.x, look.y);
        Walker::Input input;
        input.direction = Menu::wantsKeyboard() ? glm::dvec3(0.0) : readWalkKeys(window);
        input.run = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
        input.jump = app.jump;
        app.jump = false;
        walker.update(camera, input, groundIn(settings.look), seconds);
        music.setVolume(app.settings.music ? app.settings.musicVolume : 0.0f);
        renderer.moveHands(walker.motion(), glm::vec2(look), static_cast<float>(seconds));

        if (app.makeRandom)
        {
            app.makeRandom = false;
            panel.makeRandom();
            gardener.plant(panel.plant(), growth);
        }
        const Look treeLook = placeLooks[app.settings.place];
        if (gardener.update(renderer, treeLook))
        {
            // Leave the dark only when the tree is there.
            moldIsThere = growth == Growth::Mold;
            settings.look = moldIsThere ? Look::Dark : treeLook;
        }

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        drawTimer.start();
        renderer.draw(camera, settings, std::max(width, 1), std::max(height, 1));
        drawTimer.stop();
        if (app.showPanel && panel.draw(app.settings, app.steering, drawTimer.milliseconds(), gardener.message(),
                                        gardener.failed()))
        {
            gardener.plant(panel.plant(), growth);
        }
        glfwSwapBuffers(window);
    }
    glfwSetWindowUserPointer(window, nullptr);
}

int main(int argumentCount, char** arguments)
{
    const bool flat = argumentCount > 1 && std::strcmp(arguments[1], "flat") == 0;
    if (!glfwInit())
    {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);  // smooth edges
    GLFWwindow* window = glfwCreateWindow(1280, 720, "plants", nullptr, nullptr);
    int exitCode = 1;
    if (window != nullptr)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);  // vsync
        glfwSetKeyCallback(window, onKey);
        glfwSetMouseButtonCallback(window, onMouseButton);
        try
        {
            run(window, flat ? flatPlant() : roundPlant());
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
