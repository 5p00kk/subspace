// A room with a slime mold that grows on a big screen.
//
//     ./run-nvidia.sh physarum
//
// W, A, S and D walk, and the mouse looks around. Look at a word on the computer and click, or drag a bar, to control the mold. A left
// click anywhere else lets it grow, or pause. Turn the wheel up or press it while you look at the big screen, and it fills the view;
// the other way, or a step, leads back. R lets it grow again from nothing, F11 is for the full screen, and Esc quits. Later on this room will be a part of the plants program.

#include "computer.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/objects/terminal.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "shared/full_view.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <optional>

using namespace engine;

struct App
{
    CommonSettings settings;
    Controls controls;
    Physarum mold{{64, 40}};
    Computer computer{mold};  // chooses a better size
    bool aiming = false;   // we look at the computer's screen
    int zoom = 0;          // since the last frame: 1 to go to the big screen, -1 to go back, and 2 for whatever we did not do last
    bool restart = false;  // its key went down since the last frame
};

static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (action != GLFW_PRESS)
    {
        return;
    }
    switch (key)
    {
    case GLFW_KEY_R:
        app.restart = true;
        break;
    case GLFW_KEY_F11:
        app.controls.onKey(window, key, app.settings);
        break;
    case GLFW_KEY_ESCAPE:
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        break;
    default:
        break;
    }
}

static void onMouseButton(GLFWwindow* window, int button, int action, int /*mods*/)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (button == GLFW_MOUSE_BUTTON_LEFT && (action == GLFW_RELEASE || app.aiming))
    {
        app.computer.onMouseButton(action == GLFW_PRESS);
    }
    else if (button == GLFW_MOUSE_BUTTON_LEFT)
    {
        app.computer.startOrPause();
    }
    else if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_PRESS)
    {
        app.zoom = 2;
    }
}

static void onScroll(GLFWwindow* window, double /*across*/, double up)
{
    if (up != 0.0)
    {
        static_cast<App*>(glfwGetWindowUserPointer(window))->zoom = up > 0.0 ? 1 : -1;
    }
}

static void run(GLFWwindow* window)
{
    App app;
    app.controls.showMenu = false;
    app.controls.steering = true;
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetScrollCallback(window, onScroll);

    PhysarumLab room;
    Camera camera(Geometry::Flat, glm::dvec3(0.0, 0.0, 5.0), 0.08);
    Walker walker;
    FullView fullView;
    const GroundShape floor;  // a level one
    walker.stand(camera, floor);

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);
        if (app.restart)
        {
            app.computer.restart();
            app.restart = false;
        }

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);

        Walker::Input steps = readWalkKeys(window, false);
        steps.run = false;
        if (app.zoom == -1 || (app.zoom == 2 && fullView.isInside()) || steps.direction != glm::dvec3(0.0))
        {
            fullView.leave();
        }
        else if (app.zoom != 0)
        {
            fullView.enter(camera, {PhysarumLab::screenMiddle, PhysarumLab::screenHalf});
        }
        app.zoom = 0;
        if (fullView.isFree())
        {
            camera.turn(input.look.x, input.look.y);
            walker.update(camera, steps, floor, input.seconds);
            const glm::dvec3 place = camera.floorOffset();
            const glm::dvec2 allowed = PhysarumLab::walkable({place.x, place.z});
            camera.setFloorPlace(allowed.x, allowed.y);
        }
        else
        {
            fullView.update(camera, static_cast<double>(width) / static_cast<double>(height), input.seconds);
        }

        const std::optional<glm::vec2> aim = fullView.isFree() ? aimAtTerminal(camera, PhysarumLab::computer()) : std::nullopt;
        app.aiming = aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f;
        app.computer.update(aim, input.seconds);

        room.draw(camera, app.mold.picture(), app.computer.color(), app.computer.picture(), width, height, fullView.share());
        glfwSwapBuffers(window);
    }
}

int main()
{
    return runInWindow("physarum", run);
}
