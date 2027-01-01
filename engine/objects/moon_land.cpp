#include "engine/objects/moon_land.hpp"

#include "engine/core/shader.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/moon.hpp"

#include <algorithm>
#include <random>
#include <stdexcept>

namespace engine
{

static std::size_t indexOf(Geometry geometry)
{
    return geometry == Geometry::Flat ? 0 : 1;
}

// Smooth noise that repeats, from 0 to 1, and how steep it is along each axis.
static std::vector<glm::vec4> makeNoise(int cells, int perCell, bool deep)
{
    std::mt19937 random(3);
    std::uniform_real_distribution<float> part(0.0f, 1.0f);
    const int layers = deep ? cells : 1;
    std::vector<float> corners(static_cast<std::size_t>(cells * cells * layers));
    for (float& corner : corners)
    {
        corner = part(random);
    }
    const auto cornerAt = [&](int x, int y, int z)
    {
        return corners[static_cast<std::size_t>(((z % layers) * cells + y % cells) * cells + x % cells)];
    };

    const int size = cells * perCell;
    std::vector<glm::vec4> noise;
    for (int z = 0; z < (deep ? size : 1); ++z)
    {
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const glm::ivec3 cell = glm::ivec3(x, y, z) / perCell;
                const glm::vec3 inside = (glm::vec3(glm::ivec3(x, y, z) % perCell) + 0.5f) / static_cast<float>(perCell);
                const glm::vec3 blend = inside * inside * (3.0f - 2.0f * inside);
                const glm::vec3 change = 6.0f * inside * (1.0f - inside);
                glm::vec4 sum(0.0f);
                for (int i = 0; i < (deep ? 8 : 4); ++i)
                {
                    const glm::ivec3 step(i & 1, (i >> 1) & 1, i >> 2);
                    const auto weight = [&](int axis)
                    {
                        return !deep && axis == 2 ? 1.0f : step[axis] == 1 ? blend[axis] : 1.0f - blend[axis];
                    };
                    const auto slope = [&](int axis)
                    {
                        return step[axis] == 1 ? change[axis] : -change[axis];
                    };
                    const float a = weight(0);
                    const float b = weight(1);
                    const float c = weight(2);
                    sum += cornerAt(cell.x + step.x, cell.y + step.y, cell.z + step.z) *
                           glm::vec4(a * b * c, slope(0) * b * c, a * slope(1) * c, deep ? a * b * slope(2) : 0.0f);
                }
                noise.push_back(sum);
            }
        }
    }
    return noise;
}

MoonLand::MoonLand(const MoonMeshes& meshes)
    : land(uploadMesh(meshes.land)),
      loose(uploadMesh(meshes.rubble))
{
    for (std::size_t i = 0; i < meshes.stones.size(); ++i)
    {
        const MoonStone& stone = moonStones()[i];
        placed.push_back({uploadMesh(meshes.stones[i]), {}, stone.seed, glm::length(stone.middle), stone.height, 0.5f * stone.height + 1.5f * std::max(stone.foot, stone.cap) + 1.0f});
        for (const Geometry geometry : {Geometry::Flat, Geometry::Hyperbolic})
        {
            placed.back().model[indexOf(geometry)] = placeOnFloor(geometry, glm::dvec3(stone.middle.x, groundBelow(stone), stone.middle.y));
        }
    }

    // These sizes must match moon_noise.glsl.
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(2, noise);
    glBindTexture(GL_TEXTURE_2D, noise[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 512, 512, 0, GL_RGBA, GL_FLOAT, makeNoise(64, 8, false).data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_3D, noise[1]);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, 96, 96, 96, 0, GL_RGBA, GL_FLOAT, makeNoise(16, 6, true).data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
}

void MoonLand::useNoise(GLuint program, int firstUnit) const
{
    setTexture(program, "moonNoise", firstUnit, GL_TEXTURE_2D, noise[0]);
    setTexture(program, "moonNoiseCube", firstUnit + 1, GL_TEXTURE_3D, noise[1]);
}

MoonLand::~MoonLand()
{
    for (Stone& stone : placed)
    {
        destroyMesh(stone.mesh);
    }
    destroyMesh(land);
    destroyMesh(loose);
    glDeleteTextures(2, noise);
    for (const SunMap& sun : sunMaps)
    {
        glDeleteTextures(1, &sun.texture);
    }
}

void MoonLand::drawSunMap(Geometry geometry, SunMap& sun)
{
    const glm::vec3 toSun = lightDirection(Look::Moon);
    const glm::vec3 across = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), toSun));
    sun.frame = glm::transpose(glm::mat3(across, glm::cross(toSun, across), toSun));

    // The sun is so low that it sees the ground as a narrow strip.
    const int width = 4096;
    const int height = 2048;
    glGenTextures(1, &sun.texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sun.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sun.texture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot draw the shadows on the moon");
    }
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);

    const GLuint program = loadProgram({"project.glsl", "moon_place.glsl", "moon_sun.glsl", "moon_caster.vert"}, {"project.glsl", "moon_sun.glsl", "moon_caster.frag"}, Look::Moon);
    glUseProgram(program);
    setUniform(program, "sunFrame", sun.frame);
    setUniform(program, "hyperbolic", geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(geometry));
    setUniform(program, "stands", false);

    // In hyperbolic space light spreads out. A stone far away would darken everything here, although
    // it hides only a tiny part of the sun.
    const float mostAway = 21.0f;
    setUniform(program, "mostAway", 9.0f);  // for bumps of the ground even less
    land.draw();
    loose.draw();
    setUniform(program, "stands", true);
    for (const Stone& stone : placed)
    {
        if (geometry == Geometry::Hyperbolic && stone.away > mostAway)
        {
            continue;
        }
        setUniform(program, "model", glm::mat4(stone.model[indexOf(geometry)]));
        stone.mesh.draw();
    }
    glUseProgram(0);
    glDeleteProgram(program);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &framebuffer);
}

const std::vector<MoonLand::Stone>& MoonLand::stones() const
{
    return placed;
}

const Mesh& MoonLand::ground() const
{
    return land;
}

const Mesh& MoonLand::rubble() const
{
    return loose;
}

const SunMap& MoonLand::sunMap(Geometry geometry)
{
    SunMap& sun = sunMaps[indexOf(geometry)];
    if (sun.texture == 0)
    {
        drawSunMap(geometry, sun);
    }
    sun.noise = noise[1];
    return sun;
}

} // namespace engine
