// The part of RasterRenderer that draws the moon, and the noise that it shares with the mountain.
#include "engine/rendering/raster_renderer.hpp"

#include "engine/core/side_work.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <cmath>

namespace engine
{

void RasterRenderer::prepareNoise()
{
    if (!noise && !noiseMaps.valid())
    {
        noiseMaps = std::async(std::launch::async, makeNoiseMaps);
    }
}

const NoiseTextures& RasterRenderer::sharedNoise()
{
    if (!noise)
    {
        prepareNoise();
        noise = std::make_unique<NoiseTextures>(noiseMaps.get());
    }
    return *noise;
}

void RasterRenderer::prepareMoon()
{
    prepareNoise();
    if (!moon && !moonMeshes.valid())
    {
        moonMeshes = std::async(std::launch::async, makeMoonMeshes);
    }
}

MoonLand& RasterRenderer::moonLand()
{
    if (!moon)
    {
        prepareMoon();
        moon = std::make_unique<MoonLand>(moonMeshes.get(), sharedNoise());
    }
    return *moon;
}

bool RasterRenderer::prepareMoonABit(Geometry geometry)
{
    if (!isMade(moonMeshes) || !isMade(noiseMaps))
    {
        return false;
    }
    if (!noise)
    {
        sharedNoise();
    }
    else if (!moon)
    {
        moonLand();
    }
    else
    {
        moon->sunMap(geometry);
        return true;
    }
    return false;
}

// Whether any of a ball can be on the screen, from its middle as the camera sees it. In hyperbolic
// space both are in the Klein model, where straight lines are straight too.
static bool isBallVisible(const glm::vec3& middle, float radius, float aspect)
{
    const glm::vec2 half = tanHalfView * glm::vec2(aspect, 1.0f);
    const float ahead = -middle.z;
    return ahead > -radius && std::abs(middle.x) < half.x * ahead + radius * std::sqrt(1.0f + half.x * half.x) &&
           std::abs(middle.y) < half.y * ahead + radius * std::sqrt(1.0f + half.y * half.y);
}

void RasterRenderer::drawMoonLand(const Frame& frame)
{
    const MoonLand& land = moonLand();
    const int noiseUnit = 14;  // the ones before belong to nature
    const glm::mat4 view(frame.view);
    const GLuint stones = prepare(moonStonePrograms, frame);
    land.useNoise(stones, noiseUnit);
    setUniform(stones, "view", view);
    setUniform(stones, "mostAway", 42.0f);
    setUniform(stones, "bentUnits", unitsPerRadius(Geometry::Hyperbolic));
    setUniform(stones, "stands", true);
    for (const MoonLand::Stone& stone : land.stones())
    {
        const glm::dmat4& model = stone.model[frame.geometry == Geometry::Flat ? 0 : 1];
        const glm::dvec4 middle = frame.view * model * glm::dvec4(0.0, 0.5 * stone.height / unitsPerRadius(frame.geometry), 0.0, 1.0);
        if (frame.bentRadius <= 0.0f && !isBallVisible(glm::vec3(middle / middle.w), stone.size / unitsPerRadius(frame.geometry), frame.aspect))
        {
            continue;
        }
        setUniform(stones, "model", glm::mat4(model));
        if (frame.bentRadius > 0.0f)
        {
            const glm::dmat4 turned = glm::dmat4(glm::dmat3(model));
            const glm::dvec3 position = static_cast<double>(frame.settings.bend) * glm::dvec3(model[3]);
            setUniform(stones, "bentModelView", glm::mat4(frame.bentView * placeOnFloor(Geometry::Hyperbolic, position) * turned));
        }
        setUniform(stones, "shift", 3.7f * static_cast<float>(stone.seed % 16) * glm::vec3(1.0f, 0.6f, 0.3f));
        stone.mesh.draw();
    }
    setUniform(stones, "stands", false);
    setUniform(stones, "shift", glm::vec3(0.0f));
    land.rubble().draw();

    const GLuint ground = prepare(moonGroundPrograms, frame);
    land.useNoise(ground, noiseUnit);
    setUniform(ground, "view", view);
    setUniform(ground, "mostAway", 42.0f);
    setUniform(ground, "bentUnits", unitsPerRadius(Geometry::Hyperbolic));
    setUniform(ground, "stands", false);
    land.ground().draw();
}

void RasterRenderer::drawMoonSky(const Frame& frame)
{
    const GLuint program = moonSkyPrograms.use(Look::Moon);
    setUniform(program, "halfView", tanHalfView * glm::vec2(frame.aspect, 1.0f));
    setUniform(program, "cameraUp", frame.world.cameraUp);
    setUniform(program, "cameraSun", frame.world.cameraSun);
    drawBackground();
}

} // namespace engine
