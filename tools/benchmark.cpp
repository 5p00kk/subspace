// Measures how long a frame takes in every space and look, in a hidden window.
//
//     ./run-nvidia.sh benchmark [folder]
//
// With a folder it also saves the last frame of each, to compare before and after a
// change: the same code always draws the same pictures, apart from film grain.

#include "engine/engine.hpp"
#include "scene.hpp"

#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <string>
#include <vector>

using namespace engine;

static double wallTime()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void savePicture(const std::string& path, int width, int height)
{
    std::vector<char> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream file(path, std::ios::binary);
    file << "P6 " << width << " " << height << " 255\n";
    file.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
}

static void run(GLFWwindow* window, const std::string& folder)
{
    const char* spaces[] = {"flat", "hyper", "wind", "morph", "tumble"};
    const char* looks[] = {"simple", "pretty", "ugly", "jungle"};
    const int warmUp = 10;
    const int frames = 60;
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    std::printf("%s, %d x %d\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)), width, height);

    const double start = wallTime();
    Renderer renderer(makeScene());
    glFinish();
    std::printf("start-up %.2f s\n", wallTime() - start);

    for (int look = 0; look <= static_cast<int>(Look::Jungle); ++look)
    {
        for (int space = 0; space < spaceCount; ++space)
        {
            RenderSettings settings;
            settings.space = static_cast<Space>(space);
            settings.look = static_cast<Look>(look);
            settings.autoResolution = false;

            Camera camera(geometryOf(settings.space), {0.0, 2.2, 12.0}, glm::radians(-8.0));
            FreeCamera freeCamera{glm::dvec3(settings.moments)};
            Walker walker;
            walker.stand(camera, look == 0 ? GroundShape() : GroundShape(groundHeight));

            double firstFrame = wallTime();
            double begin = 0.0;
            for (int frame = 0; frame < frames; ++frame)
            {
                glfwSetTime(100.005 + frame / 60.0);  // clouds and grain follow this clock
                if (frame == warmUp)
                {
                    begin = wallTime();
                }
                camera.turn(0.002, 0.0);
                freeCamera.turn(0.002, 0.0, 0.0);
                renderer.moveHands(walker.motion(), glm::vec2(0.0f), 1.0f / 60.0f);
                if (settings.space == Space::Tumble)
                {
                    renderer.draw(freeCamera, settings, width, height);
                }
                else
                {
                    renderer.draw(camera, settings, width, height);
                }
                glFinish();
                if (frame == 0)
                {
                    firstFrame = wallTime() - firstFrame;
                }
            }
            const double each = (wallTime() - begin) / (frames - warmUp);
            const std::string name = std::string(looks[look]) + "-" + spaces[space];
            std::printf("%-14s %6.2f ms   first frame %4.0f ms\n", name.c_str(), 1000.0 * each,
                        1000.0 * firstFrame);
            std::fflush(stdout);
            if (!folder.empty())
            {
                savePicture(folder + "/" + name + ".ppm", width, height);
            }
            if (const GLenum error = glGetError(); error != GL_NO_ERROR)
            {
                std::printf("OpenGL error %u\n", error);
            }
        }
    }
}

int main(int argumentCount, char** arguments)
{
    if (!glfwInit())
    {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(1920, 1080, "benchmark", nullptr, nullptr);
    int exitCode = 1;
    if (window != nullptr)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(0);
        try
        {
            run(window, argumentCount > 1 ? arguments[1] : "");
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
