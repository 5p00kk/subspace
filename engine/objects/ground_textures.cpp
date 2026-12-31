#include "engine/objects/ground_textures.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/objects/cave.hpp"

namespace engine
{

static void uploadSand(GLuint texture, const SandTexture& sand)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sand.size, sand.size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 sand.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Keeps the sand sharp when seen at a shallow angle.
    if (glfwExtensionSupported("GL_EXT_texture_filter_anisotropic"))
    {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.0f);
    }
}

GroundTextures::GroundTextures(const SandTexture& ripples, const SandTexture& grains,
                               const GroundMap& map)
    : reach(map.reach)
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(unitCount, textures);
    uploadSand(textures[0], ripples);
    uploadSand(textures[1], grains);
    glBindTexture(GL_TEXTURE_2D, textures[2]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, map.size, map.size, 0, GL_RGB, GL_FLOAT,
                 map.cells.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    const CaveMap cave = makeCaveMap();
    glBindTexture(GL_TEXTURE_2D, textures[3]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, cave.size, cave.size, 0, GL_RG, GL_FLOAT, cave.cells.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

    const std::vector<float> noise = makeCaveNoise();
    glBindTexture(GL_TEXTURE_3D, textures[4]);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R16F, caveNoiseSize, caveNoiseSize, caveNoiseSize, 0, GL_RED, GL_FLOAT, noise.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
}

GroundTextures::~GroundTextures()
{
    glDeleteTextures(unitCount, textures);
}

void GroundTextures::use(GLuint program, int firstUnit) const
{
    setTexture(program, "sandRipples", firstUnit, GL_TEXTURE_2D, textures[0]);
    setTexture(program, "sandGrains", firstUnit + 1, GL_TEXTURE_2D, textures[1]);
    setTexture(program, "groundMap", firstUnit + 2, GL_TEXTURE_2D, textures[2]);
    setTexture(program, "caveMap", firstUnit + 3, GL_TEXTURE_2D, textures[3]);
    setTexture(program, "caveNoiseCube", firstUnit + 4, GL_TEXTURE_3D, textures[4]);
    setUniform(program, "groundReach", reach);
}

} // namespace engine
