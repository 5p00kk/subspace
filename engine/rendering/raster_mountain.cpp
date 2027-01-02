// The part of RasterRenderer that draws the top of the mountain.
#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/core/side_work.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace engine
{

void RasterRenderer::prepareMountain()
{
    prepareNoise();
    if (!mountain && !mountainMeshes.valid())
    {
        mountainMeshes = std::async(std::launch::async, makeMountainMeshes);
        cloudMap = std::async(std::launch::async, makeCloudMap);
    }
}

MountainLand& RasterRenderer::mountainLand()
{
    if (!mountain)
    {
        prepareMountain();
        mountain = std::make_unique<MountainLand>(mountainMeshes.get(), cloudMap.get(), sharedNoise());
    }
    while (!mountain->paintABit())
    {
    }
    return *mountain;
}

bool RasterRenderer::prepareMountainABit(Geometry geometry)
{
    if (!isMade(mountainMeshes) || !isMade(cloudMap) || !isMade(noiseMaps))
    {
        return false;
    }
    if (!noise)
    {
        sharedNoise();
    }
    else if (!mountain)
    {
        mountain = std::make_unique<MountainLand>(mountainMeshes.get(), cloudMap.get(), *noise);
    }
    else if (mountain->paintABit())
    {
        mountain->sunMap(geometry);
        return true;
    }
    return false;
}

// What mountain_land.vert needs.
void RasterRenderer::setLand(GLuint program, const Frame& frame)
{
    setUniform(program, "hyperbolic", frame.geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(frame.geometry));
    setUniform(program, "curveUnits", unitsPerRadius(Geometry::Hyperbolic));
    setUniform(program, "view", glm::mat4(frame.view));
    setUniform(program, "projection", frame.projection);
    setUniform(program, "bentRadius", frame.bentRadius);
    setUniform(program, "bentView", glm::mat4(frame.bentView));
    setUniform(program, "lowered", 0.0f);
}

void RasterRenderer::setSight(GLuint program, const Frame& frame)
{
    // In curved space the sun and what is up tell where things are in the sky.
    const glm::vec3 up = frame.world.cameraUp;
    const glm::vec3 ahead = glm::normalize(frame.world.cameraSun - glm::dot(frame.world.cameraSun, up) * up);
    const glm::vec3 sun = lightDirection(Look::Mountain);
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    const glm::vec3 worldAhead = glm::normalize(glm::vec3(sun.x, 0.0f, sun.z));
    const glm::mat3 worldFromView = glm::mat3(worldUp, worldAhead, glm::cross(worldUp, worldAhead)) * glm::transpose(glm::mat3(up, ahead, glm::cross(up, ahead)));
    setUniform(program, "worldFromView", worldFromView);
    setUniform(program, "sunPlace", worldFromView * frame.world.cameraSun);
    setUniform(program, "halfView", tanHalfView * glm::vec2(frame.aspect, 1.0f));

    const bool curved = frame.geometry == Geometry::Hyperbolic;
    glm::vec3 eye(frame.world.worldFromCamera[3]);
    glm::mat4 turn = frame.world.worldFromCamera;
    if (curved)
    {
        // Back to flat coordinates, see intoFlat() in project.glsl.
        const float away = std::max(glm::length(glm::vec2(eye.x, eye.z)), 1e-6f);
        const float floor = std::asinh(away / std::sqrt(1.0f + eye.y * eye.y)) / away;
        eye = unitsPerRadius(frame.geometry) * glm::vec3(eye.x * floor, std::asinh(eye.y), eye.z * floor);
    }
    else if (frame.bentRadius > 0.0f)
    {
        turn = glm::mat4(inverseMovement(Geometry::Hyperbolic, frame.bentView));
    }
    setUniform(program, "curveRadius", curved ? unitsPerRadius(frame.geometry) : frame.bentRadius);
    setUniform(program, "curveTurn", turn);
    setUniform(program, "lower", curved || frame.bentRadius > 0.0f ? turn[3].y : 0.0f);
    setUniform(program, "eyePlace", eye);
}

void RasterRenderer::drawCloudPicture(const Frame& frame, int fullWidth)
{
    const float share = 0.36f;  // of the window, along each side
    const int width = std::max(static_cast<int>(share * static_cast<float>(fullWidth)), 1);
    const int height = std::max(static_cast<int>(share * static_cast<float>(frame.height)), 1);
    if (cloudPicture.framebuffer == 0)
    {
        glGenFramebuffers(1, &cloudPicture.framebuffer);
        glGenTextures(1, &cloudPicture.color);
        glGenRenderbuffers(1, &cloudPicture.depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, cloudPicture.framebuffer);
    if (cloudPicture.width != width || cloudPicture.height != height)
    {
        cloudPicture.width = width;
        cloudPicture.height = height;
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, cloudPicture.color);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R11F_G11F_B10F, width, height, 0, GL_RGB, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindRenderbuffer(GL_RENDERBUFFER, cloudPicture.depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, cloudPicture.color, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, cloudPicture.depth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error("cannot draw the clouds");
        }
    }
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Leave out what the ground hides. It is a little lower here, so that no edge of it shows later.
    const MountainLand& land = mountainLand();
    const GLuint depth = mountainDepthPrograms.use(Look::Mountain);
    setLand(depth, frame);
    setUniform(depth, "lowered", 0.6f);
    land.land().draw();

    const GLuint program = mountainCloudPrograms.use(Look::Mountain);
    land.use(program, 1);
    setSight(program, frame);
    setUniform(program, "pixelAngle", pixelSize(height));
    drawBackground();
    bindDrawTarget();
}

void RasterRenderer::drawMountainSky(const Frame& frame)
{
    const GLuint program = mountainSkyPrograms.use(Look::Mountain);
    mountainLand().use(program, 1);
    setSight(program, frame);
    setTexture(program, "cloudPicture", 12, GL_TEXTURE_2D, cloudPicture.color);
    drawBackground();
}

void RasterRenderer::drawPeaks(const Frame& frame)
{
    const GLuint program = mountainPeakPrograms.use(Look::Mountain);
    mountainLand().use(program, 1);
    setSight(program, frame);
    setUniform(program, "farProjection", makeProjection(Geometry::Flat, frame.aspect, Look::Mountain));
    mountainLand().peaks().draw();
}

void RasterRenderer::drawMountain(const Frame& frame)
{
    const MountainLand& land = mountainLand();
    const int firstUnit = 14;  // the ones before belong to nature
    const auto prepareLand = [&](LookProgram& programs)
    {
        const GLuint program = prepare(programs, frame);
        land.use(program, firstUnit);
        setLand(program, frame);
    };
    prepareLand(mountainThingPrograms);
    land.things(frame.geometry).draw();
    prepareLand(mountainGroundPrograms);
    land.land().draw();
    if (frame.geometry == Geometry::Flat && frame.bentRadius <= 0.0f)
    {
        drawPeaks(frame);
        drawMountainSky(frame);
    }

    const GLuint flakes = mountainFlakePrograms.use(Look::Mountain);
    setLand(flakes, frame);
    setSight(flakes, frame);
    setUniform(flakes, "pixelAngle", pixelSize(frame.height));
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glEnable(GL_PROGRAM_POINT_SIZE);
    emptyVertices.draw(1400, GL_POINTS);
    glDisable(GL_PROGRAM_POINT_SIZE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace engine
