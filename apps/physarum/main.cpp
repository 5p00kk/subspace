// A room with a slime mold that grows on a big screen.
//
//     ./run-nvidia.sh physarum
//
// W, A, S and D walk, and the mouse looks around. Look at a word on the computer and click to control the mold. R lets
// it grow again from nothing, F11 is for the full screen, and Esc quits. Later on this room will be a part of the plants program.

#include "computer.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/objects/terminal.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

using namespace engine;

struct App
{
    CommonSettings settings;
    Controls controls;
    PhysarumGrowth growth{PhysarumLab::screenWidth, PhysarumLab::screenHeight};
    Computer computer{growth};
    bool aiming = false;   // we look at the computer's screen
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
}

static void run(GLFWwindow* window)
{
    App app;
    app.controls.showMenu = false;
    app.controls.steering = true;
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);

    PhysarumLab room;
    std::vector<std::uint8_t> picture;
    Camera camera(Geometry::Flat, glm::dvec3(0.0, 0.0, 5.0), 0.08);
    Walker walker;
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
        if (app.growth.takePicture(picture))
        {
            room.show(picture);
        }

        camera.turn(input.look.x, input.look.y);
        Walker::Input steps = readWalkKeys(window, false);
        steps.run = false;
        walker.update(camera, steps, floor, input.seconds);
        const glm::dvec3 place = camera.floorOffset();
        const glm::dvec2 allowed = PhysarumLab::walkable({place.x, place.z});
        camera.setFloorPlace(allowed.x, allowed.y);

        const std::optional<glm::vec2> aim = aimAtTerminal(camera, PhysarumLab::computer());
        app.aiming = aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f;
        app.computer.draw(room.picture(), aim, input.seconds);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        room.draw(camera, app.computer.picture(), std::max(width, 1), std::max(height, 1));
        glfwSwapBuffers(window);
    }
}

int main()
{
    return runInWindow("physarum", run);
}
