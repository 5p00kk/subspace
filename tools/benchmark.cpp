// Measures how long a frame takes in every scene of the apps, in a hidden window.
//
//     ./run-nvidia.sh benchmark [folder]
//
// With a folder it also saves the last frame of each, to compare before and after a
// change: the same code always draws the same pictures, apart from film grain.

#include "engine/engine.hpp"
#include "hyperspace/scene.hpp"
#include "plants/plants.hpp"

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

// Where to save pictures (nowhere if the folder is empty), and how big they are.
struct Output
{
    std::string folder;
    int width = 0;
    int height = 0;
};

static void measure(Renderer& renderer, const std::string& name, RenderSettings settings, Camera camera,
                    const Output& output)
{
    const int warmUp = 10;
    const int frames = 60;
    settings.autoResolution = false;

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
        renderer.moveHands(Motion(), glm::vec2(0.0f), 1.0f / 60.0f);
        renderer.draw(camera, settings, output.width, output.height);
        glFinish();
        if (frame == 0)
        {
            firstFrame = wallTime() - firstFrame;
        }
    }
    const double each = (wallTime() - begin) / (frames - warmUp);
    std::printf("%-18s %6.2f ms   first frame %4.0f ms\n", name.c_str(), 1000.0 * each, 1000.0 * firstFrame);
    std::fflush(stdout);
    if (!output.folder.empty())
    {
        savePicture(output.folder + "/" + name + ".ppm", output.width, output.height);
    }
    if (const GLenum error = glGetError(); error != GL_NO_ERROR)
    {
        std::printf("OpenGL error %u\n", error);
    }
}

static void measureHyperspace(const Output& output)
{
    const char* spaces[] = {"flat", "hyper", "wind", "morph"};
    const char* looks[] = {"simple", "pretty", "ugly", "jungle"};
    for (int look = 0; look <= static_cast<int>(Look::Jungle); ++look)
    {
        // A new one each time: the hands keep moving, and what was drawn before must not matter.
        Renderer renderer(makeScene());
        for (int space = 0; space < spaceCount; ++space)
        {
            RenderSettings settings;
            settings.space = static_cast<Space>(space);
            settings.look = static_cast<Look>(look);
            Camera camera(geometryOf(settings.space), {0.0, 2.2, 12.0}, glm::radians(-8.0));
            Walker walker;
            walker.stand(camera, groundIn(settings.look));
            measure(renderer, std::string(looks[look]) + "-" + spaces[space], settings, camera, output);
        }
    }
}

static void measurePlants(const Output& output)
{
    struct Place
    {
        const char* name;
        Look look;
        Growth growth;
    };
    const Place places[] = {{"lab", Look::Lab, Growth::Tree},
                           {"beach", Look::Pretty, Growth::Tree},
                           {"jungle", Look::Jungle, Growth::Tree},
                           {"moon", Look::Moon, Growth::Tree},
                           {"mountain", Look::Mountain, Growth::Tree},
                           {"glitch", Look::Glitch, Growth::Tree},
                           {"mold", Look::Dark, Growth::Mold}};
    for (const Place& place : places)
    {
        Renderer renderer(makePlantScene(roundPlant(), place.look, place.growth));
        RenderSettings settings;
        settings.look = place.look;
        const std::string name = std::string("plant-") + place.name;
        measure(renderer, name, settings, Camera(Geometry::Flat, {0.0, 1.9, 5.0}, 0.15), output);
        measure(renderer, name + "-near", settings, Camera(Geometry::Flat, {0.3, 1.9, 1.1}, 0.0), output);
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
    GLFWwindow* window = glfwCreateWindow(2560, 1440, "benchmark", nullptr, nullptr);
    int exitCode = 1;
    if (window != nullptr)
    {
        glfwMakeContextCurrent(window);
        glfwSwapInterval(0);
        try
        {
            Output output;
            output.folder = argumentCount > 1 ? arguments[1] : "";
            glfwGetFramebufferSize(window, &output.width, &output.height);
            std::printf("%s, %d x %d\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)), output.width,
                        output.height);
            measureHyperspace(output);
            measurePlants(output);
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
