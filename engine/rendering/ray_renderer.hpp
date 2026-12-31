#pragma once

#include "engine/core/box.hpp"
#include "engine/core/camera.hpp"
#include "engine/core/free_camera.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/render_settings.hpp"

#include <vector>

namespace engine
{

// Draws spaces where light bends (wind, morphing and tumbling space) by following
// one ray per pixel in a fragment shader.
class RayRenderer
{
public:
    explicit RayRenderer(const std::vector<Box>& boxes);
    ~RayRenderer();
    RayRenderer(const RayRenderer&) = delete;
    RayRenderer& operator=(const RayRenderer&) = delete;

    // Wind or morphing space, whichever is selected. "nature" may be null in the simple look.
    void drawFloorSpace(const Camera& camera, const Nature* nature, const RenderSettings& settings,
                        int width, int height);
    void drawTumbleSpace(const FreeCamera& camera, const RenderSettings& settings, int width,
                         int height);

private:
    // Measures how long the rays take, and picks a resolution they can keep up with.
    void readTimer();
    float chooseResolution(const RenderSettings& settings, bool moved, int width, int height);

    void resizeImage(int width, int height);

    // Start drawing rays with a program, and finish by showing them in the window.
    // "viewpoint" is everything that decides what this space looks like right now.
    GLuint begin(LookProgram& programs, const RenderSettings& settings, const std::vector<float>& viewpoint,
               int width, int height);
    void finish(Look look, bool moving, int width, int height);

    std::vector<Box> boxes;
    LookProgram windPrograms;
    LookProgram morphPrograms;
    LookProgram tumblePrograms;
    LookProgram copyPrograms;
    GLuint emptyVertexArray = 0;

    // Rays are drawn into this image first, so their resolution can differ from the screen's.
    GLuint framebuffer = 0;
    GLuint image = 0;
    int imageWidth = 0;
    int imageHeight = 0;

    // While nothing changes, each frame shifts the rays by part of a pixel and is
    // averaged into the image. Edges get smooth, and after enough frames we can rest.
    std::vector<float> lastViewpoint;
    int framesInImage = 0;

    GLuint timer = 0;
    bool timerRunning = false;   // waiting for the graphics card's answer
    double timedPixels = 0.0;
    double secondsPerPixel = 0.0;  // 0 until the first answer
    float resolution = 0.6f;       // the one in use when it is automatic
};

} // namespace engine
