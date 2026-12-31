#include "engine/rendering/ray_renderer.hpp"

#include "engine/core/geometry.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace engine
{

static const std::size_t maxBoxes = 16;  // must match floor_rays.glsl
static const int framesToAverage = 48;

// Numbers from 0 to 1 that spread out evenly however many you take (Halton).
static float spread(int index, int base)
{
    float result = 0.0f;
    float fraction = 1.0f;
    for (; index > 0; index /= base)
    {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(index % base);
    }
    return result;
}

static void sendBoxes(GLuint program, const std::vector<Box>& boxes)
{
    std::vector<glm::vec3> centers;
    std::vector<glm::vec3> halfSizes;
    std::vector<glm::vec3> faceColors;
    float top = 0.0f;
    for (const Box& box : boxes)
    {
        centers.push_back(box.center);
        halfSizes.push_back(box.size * 0.5f);
        top = std::max(top, box.center.y + box.size.y * 0.5f);
        faceColors.insert(faceColors.end(), box.faceColors.begin(), box.faceColors.end());
    }

    const GLsizei count = static_cast<GLsizei>(boxes.size());
    glUniform1i(glGetUniformLocation(program, "boxCount"), count);
    glUniform1f(glGetUniformLocation(program, "boxTop"), top);
    glUniform3fv(glGetUniformLocation(program, "boxCenter"), count,
                 reinterpret_cast<const float*>(centers.data()));
    glUniform3fv(glGetUniformLocation(program, "boxHalfSize"), count,
                 reinterpret_cast<const float*>(halfSizes.data()));
    glUniform3fv(glGetUniformLocation(program, "boxFaceColor"), count * 6,
                 reinterpret_cast<const float*>(faceColors.data()));
}

static std::vector<std::string> floorSpace(const std::string& lightFile)
{
    return {"look.glsl", "ground.glsl", "sand.glsl", "ash.glsl", "moss.glsl", "trees.glsl", "floor_rays.glsl", lightFile};
}

RayRenderer::RayRenderer(const std::vector<Box>& sceneBoxes)
    : boxes(sceneBoxes),
      windPrograms({"fullscreen.vert"}, floorSpace("wind.glsl")),
      morphPrograms({"fullscreen.vert"}, floorSpace("morph.glsl")),
      tumblePrograms({"fullscreen.vert"}, {"look.glsl", "tumble.frag"}),
      copyPrograms({"fullscreen.vert"}, {"copy.frag"})
{
    if (boxes.size() > maxBoxes)
    {
        throw std::runtime_error("floor_rays.glsl takes at most 16 boxes");
    }

    glGenVertexArrays(1, &emptyVertexArray);
    glGenFramebuffers(1, &framebuffer);
    glGenTextures(1, &image);
    glGenQueries(1, &timer);
}

RayRenderer::~RayRenderer()
{
    glDeleteQueries(1, &timer);
    glDeleteTextures(1, &image);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteVertexArrays(1, &emptyVertexArray);
}

void RayRenderer::resizeImage(int width, int height)
{
    if (width == imageWidth && height == imageHeight)
    {
        return;
    }
    imageWidth = width;
    imageHeight = height;

    glBindTexture(GL_TEXTURE_2D, image);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot draw into the ray image");
    }
}

void RayRenderer::readTimer()
{
    // Never wait for the answer; that would stall the program.
    GLint ready = GL_FALSE;
    if (timerRunning)
    {
        glGetQueryObjectiv(timer, GL_QUERY_RESULT_AVAILABLE, &ready);
    }
    if (ready)
    {
        GLuint64 nanoseconds = 0;
        glGetQueryObjectui64v(timer, GL_QUERY_RESULT, &nanoseconds);
        timerRunning = false;
        const double measured = static_cast<double>(nanoseconds) * 1e-9 / timedPixels;
        secondsPerPixel = secondsPerPixel == 0.0 ? measured : glm::mix(secondsPerPixel, measured, 0.15);
    }
}

float RayRenderer::chooseResolution(const RenderSettings& settings, bool moved, int width, int height)
{
    if (!settings.autoResolution || settings.look == Look::Simple)
    {
        return settings.resolution;
    }

    // Changing it restarts the picture, so only do that while it restarts anyway.
    if (moved && secondsPerPixel > 0.0)
    {
        // Out of the 1/60 second for a frame, leave time for everything else. The hands
        // take longer in a bigger window.
        const double pixels = static_cast<double>(width) * static_cast<double>(height);
        const double budget = std::max(0.0115 - 1.6e-9 * pixels, 0.004);  // seconds
        const float best = static_cast<float>(std::sqrt(budget / (secondsPerPixel * pixels)));

        // Go in steps, and ignore small differences, so that it does not flicker.
        if (std::abs(best - resolution) > 0.06f)
        {
            resolution = std::clamp(0.05f * std::floor(best / 0.05f), 0.35f, 1.0f);
        }
    }
    return resolution;
}

GLuint RayRenderer::begin(LookProgram& programs, const RenderSettings& settings,
                          const std::vector<float>& viewpoint, int width, int height)
{
    const GLuint program = programs.use(settings.look);

    // Start over as soon as anything that affects the picture is different.
    std::vector<float> current = viewpoint;
    current.insert(current.end(), {static_cast<float>(program), settings.stepSize,
                                   static_cast<float>(settings.look), settings.resolution,
                                   settings.autoResolution ? 1.0f : 0.0f,
                                   static_cast<float>(width), static_cast<float>(height)});
    const bool moved = current != lastViewpoint;
    if (!lastViewpoint.empty() && lastViewpoint.size() > viewpoint.size() &&
        lastViewpoint[viewpoint.size()] != static_cast<float>(program))
    {
        secondsPerPixel = 0.0;  // another space, with other costs
    }
    if (moved)
    {
        lastViewpoint = current;
        framesInImage = 0;
    }
    readTimer();
    const float scale = chooseResolution(settings, moved, width, height);
    const auto scaled = [scale](int size)
    {
        return std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * scale)));
    };
    resizeImage(scaled(width), scaled(height));

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(emptyVertexArray);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, imageWidth, imageHeight);

    glm::vec2 jitter(0.0f);
    if (framesInImage > 0)
    {
        jitter = glm::vec2(spread(framesInImage, 2), spread(framesInImage, 3)) - 0.5f;
    }
    glUniform2fv(glGetUniformLocation(program, "jitter"), 1, glm::value_ptr(jitter));
    glUniform2f(glGetUniformLocation(program, "imageSize"), static_cast<float>(imageWidth),
                static_cast<float>(imageHeight));
    glUniform1f(glGetUniformLocation(program, "tanHalfFov"), std::tan(verticalFieldOfView * 0.5f));
    glUniform1f(glGetUniformLocation(program, "stepSize"), settings.stepSize);
    glUniform3fv(glGetUniformLocation(program, "skyColor"), 1, glm::value_ptr(skyColor));
    glUniform3fv(glGetUniformLocation(program, "sunDirection"), 1, glm::value_ptr(sunDirection));
    return program;
}

void RayRenderer::finish(Look look, bool moving, int width, int height)
{
    // The simple look keeps its crisp single frame. If the scene itself moves, we never
    // stop, and keep only the last few frames.
    const int wanted = look == Look::Simple ? 1 : framesToAverage;
    const int kept = moving ? 10 : wanted;
    if (framesInImage < wanted || moving)
    {
        // Give the new frame an equal share: image = image * (1 - share) + frame * share.
        // The first frame must replace the image outright. A new image can hold "not a
        // number" values, and those survive even when multiplied by zero.
        if (framesInImage > 0)
        {
            glEnable(GL_BLEND);
        }
        glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
        glBlendColor(0.0f, 0.0f, 0.0f, 1.0f / static_cast<float>(std::min(framesInImage + 1, kept)));
        const bool measure = !timerRunning;
        if (measure)
        {
            glBeginQuery(GL_TIME_ELAPSED, timer);
        }
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (measure)
        {
            glEndQuery(GL_TIME_ELAPSED);
            timerRunning = true;
            timedPixels = static_cast<double>(imageWidth) * static_cast<double>(imageHeight);
        }
        glDisable(GL_BLEND);
        framesInImage = framesInImage < 100000 ? framesInImage + 1 : 1;
    }

    // Stretch our image over the window.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    const GLuint copyProgram = copyPrograms.use(look);
    glUniform1i(glGetUniformLocation(copyProgram, "smoothEdges"),
                look != Look::Simple && framesInImage < 4 ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, image);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

static void append(std::vector<float>& list, const float* values, int count)
{
    list.insert(list.end(), values, values + count);
}

void RayRenderer::drawFloorSpace(const Camera& camera, const Nature* nature,
                                 const RenderSettings& settings, int width, int height)
{
    const bool wind = settings.space == Space::Wind;
    const Whirlpool& whirlpool = settings.whirlpool;
    const Morph& morph = settings.morph;
    const glm::mat4 eye(inverseMovement(camera.geometry(), camera.view()));  // camera -> world

    std::vector<float> viewpoint;
    append(viewpoint, glm::value_ptr(eye), 16);
    if (wind)
    {
        viewpoint.insert(viewpoint.end(), {whirlpool.swirl, whirlpool.pull, whirlpool.core,
                                           settings.showWind ? 1.0f : 0.0f});
    }
    else
    {
        viewpoint.insert(viewpoint.end(), {morph.shape, morph.strength});
    }
    viewpoint.push_back(settings.showGrid ? 1.0f : 0.0f);
    const GLuint program = begin(wind ? windPrograms : morphPrograms, settings, viewpoint, width, height);
    if (settings.look == Look::Simple)
    {
        sendBoxes(program, boxes);
    }
    else
    {
        nature->use(program, Geometry::Flat);
    }
    glUniform1i(glGetUniformLocation(program, "showGrid"), settings.showGrid ? 1 : 0);

    const glm::mat3 eyeRotation(eye);
    const glm::vec3 eyePosition(eye[3]);
    glUniform3fv(glGetUniformLocation(program, "eyePosition"), 1, glm::value_ptr(eyePosition));
    glUniformMatrix3fv(glGetUniformLocation(program, "eyeRotation"), 1, GL_FALSE,
                       glm::value_ptr(eyeRotation));

    if (wind)
    {
        glUniform1f(glGetUniformLocation(program, "swirl"), whirlpool.swirl);
        glUniform1f(glGetUniformLocation(program, "pull"), whirlpool.pull);
        glUniform1f(glGetUniformLocation(program, "core"), whirlpool.core);
        glUniform1i(glGetUniformLocation(program, "showWind"), settings.showWind ? 1 : 0);
    }
    else
    {
        // Negative, so that distances shrink with height and the floor curls up
        // around us. Positive would curl it away, out of sight.
        glUniform1f(glGetUniformLocation(program, "stretchX"), -morph.strength);
        glUniform1f(glGetUniformLocation(program, "stretchZ"), -morph.strength * morph.shape);
    }
    finish(settings.look, settings.look == Look::Ugly || settings.look == Look::Jungle, width, height);
}

void RayRenderer::drawTumbleSpace(const FreeCamera& camera, const RenderSettings& settings, int width,
                                  int height)
{
    const glm::dquat turned = camera.place();
    const glm::vec4 place(turned.x, turned.y, turned.z, turned.w);
    const glm::vec3 offset(camera.flatOffset());
    const glm::mat3 axes(camera.axes());

    std::vector<float> viewpoint;
    append(viewpoint, glm::value_ptr(place), 4);
    append(viewpoint, glm::value_ptr(offset), 3);
    append(viewpoint, glm::value_ptr(axes), 9);
    append(viewpoint, glm::value_ptr(settings.moments), 3);
    viewpoint.push_back(settings.flatCopy ? 1.0f : 0.0f);
    const GLuint tumbleProgram = begin(tumblePrograms, settings, viewpoint, width, height);

    glUniform4fv(glGetUniformLocation(tumbleProgram, "eyePlace"), 1, glm::value_ptr(place));
    glUniform1i(glGetUniformLocation(tumbleProgram, "flatCopy"), settings.flatCopy ? 1 : 0);
    glUniform3fv(glGetUniformLocation(tumbleProgram, "eyeOffset"), 1, glm::value_ptr(offset));
    glUniformMatrix3fv(glGetUniformLocation(tumbleProgram, "eyeRotation"), 1, GL_FALSE,
                       glm::value_ptr(axes));
    glUniform3fv(glGetUniformLocation(tumbleProgram, "moments"), 1,
                 glm::value_ptr(settings.moments));
    finish(settings.look, false, width, height);
}

} // namespace engine
