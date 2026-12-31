// The smallest useful program: walk through a hyperbolic desert.
// W, A, S and D walk, the arrow keys look around, space jumps and Esc quits.

#include "engine/engine.hpp"

#include <algorithm>
#include <cstdio>
#include <exception>

static double axis(GLFWwindow* window, int positive, int negative)
{
    return static_cast<double>(glfwGetKey(window, positive) - glfwGetKey(window, negative));
}

static void run(GLFWwindow* window)
{
    // Three trees. Their feet stand on the dunes.
    engine::Scene scene;
    for (int i = 0; i < 3; ++i)
    {
        const float x = 5.0f * static_cast<float>(i - 1);
        const glm::vec3 green(0.085f, 0.165f, 0.030f);
        scene.trees.push_back({{x, engine::groundHeight(x, 0.0f) - 0.08f, 0.0f}, 0.0f, 1.0f, i, green});
    }

    engine::RenderSettings settings;
    settings.space = engine::Space::Hyperbolic;
    settings.look = engine::Look::Pretty;

    engine::Renderer renderer(scene);
    engine::Camera camera(engine::geometryOf(settings.space), {0.0, 0.0, 12.0}, 0.0);
    engine::Walker walker;
    walker.stand(camera, engine::groundHeight);

    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window) && glfwGetKey(window, GLFW_KEY_ESCAPE) != GLFW_PRESS)
    {
        const double now = glfwGetTime();
        const double seconds = std::min(now - lastTime, 0.1);
        lastTime = now;

        const glm::dvec2 look(1.5 * seconds * axis(window, GLFW_KEY_LEFT, GLFW_KEY_RIGHT),
                              1.5 * seconds * axis(window, GLFW_KEY_UP, GLFW_KEY_DOWN));
        camera.turn(look.x, look.y);

        engine::Walker::Input input;
        input.direction = {axis(window, GLFW_KEY_D, GLFW_KEY_A), 0.0, axis(window, GLFW_KEY_S, GLFW_KEY_W)};
        input.direction /= std::max(glm::length(input.direction), 1.0);
        input.jump = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        walker.update(camera, input, engine::groundHeight, seconds);
        renderer.moveHands(walker.motion(), glm::vec2(look), static_cast<float>(seconds));

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        renderer.draw(camera, settings, std::max(width, 1), std::max(height, 1));
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
}

int main()
{
    if (!glfwInit())
    {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "minimal", nullptr, nullptr);
    int exitCode = 1;
    if (window != nullptr)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);
        try
        {
            run(window);
            exitCode = 0;
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "error: %s\n", error.what());
        }
    }
    glfwTerminate();
    return exitCode;
}
