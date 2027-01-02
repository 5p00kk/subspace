#include "engine/objects/sun_map.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/core/shader.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <random>
#include <stdexcept>
#include <vector>

namespace engine
{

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

// These sizes must match moon_noise.glsl.
NoiseMaps makeNoiseMaps()
{
    return {makeNoise(64, 8, false), makeNoise(16, 6, true)};
}

NoiseTextures::NoiseTextures(const NoiseMaps& maps)
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(2, textures);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 512, 512, 0, GL_RGBA, GL_FLOAT, maps.flat.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_3D, textures[1]);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, 96, 96, 96, 0, GL_RGBA, GL_FLOAT, maps.cube.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
}

NoiseTextures::~NoiseTextures()
{
    glDeleteTextures(2, textures);
}

void NoiseTextures::use(GLuint program, int firstUnit) const
{
    setTexture(program, "moonNoise", firstUnit, GL_TEXTURE_2D, textures[0]);
    setTexture(program, "moonNoiseCube", firstUnit + 1, GL_TEXTURE_3D, textures[1]);
}

GLuint NoiseTextures::cube() const
{
    return textures[1];
}

SunMap makeSunMap(Look look, const std::function<void(GLuint)>& drawAll)
{
    SunMap sun;
    const glm::vec3 toSun = lightDirection(look);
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
        throw std::runtime_error("cannot draw the shadows of the land");
    }
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);

    const GLuint program = loadProgram({"project.glsl", "moon_place.glsl", "moon_sun.glsl", "moon_caster.vert"}, {"project.glsl", "moon_sun.glsl", "moon_caster.frag"}, look);
    glUseProgram(program);
    setUniform(program, "sunFrame", sun.frame);
    drawAll(program);
    glUseProgram(0);
    glDeleteProgram(program);
    bindDrawTarget();
    glDeleteFramebuffers(1, &framebuffer);
    return sun;
}

} // namespace engine
