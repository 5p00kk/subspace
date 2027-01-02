#include "engine/objects/ground_textures.hpp"

#include "engine/core/look.hpp"
#include "engine/core/uniforms.hpp"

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

static void uploadMap(GLuint texture, const GroundMap& map)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, map.size, map.size, 0, GL_RGB, GL_FLOAT,
                 map.cells.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

GroundTextures::GroundTextures(const SandTexture& ripples, const SandTexture& grains,
                               const GroundMap& dunes, const GroundMap& craters, const GroundMap& mountain)
    : reach(dunes.reach)
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(textureCount, textures);
    uploadSand(textures[0], ripples);
    uploadSand(textures[1], grains);
    uploadMap(textures[2], dunes);
    uploadMap(textures[3], craters);  // these cover the same area
    uploadMap(textures[4], mountain);
}

GroundTextures::~GroundTextures()
{
    glDeleteTextures(textureCount, textures);
    destroyPainting(moss);
    destroyPainting(stone);
}

void GroundTextures::paintMoss()
{
    if (moss.colors != 0)
    {
        return;
    }

    // Half of what moss.glsl says they cover.
    const auto paint = [](int size, float reach, bool stones)
    {
        return makePainting({"look.glsl", "seamless.glsl", "moss_picture.frag"}, Look::Jungle, size, reach, [stones](GLuint program)
        {
            setUniform(program, "stones", stones);
        }, true);
    };
    moss = paint(2048, 1.5f, false);
    stone = paint(1024, 1.2f, true);
}

void GroundTextures::useMoss(GLuint program, int firstUnit) const
{
    setTexture(program, "mossColors", firstUnit, GL_TEXTURE_2D, moss.colors);
    setTexture(program, "mossSlopes", firstUnit + 1, GL_TEXTURE_2D, moss.slopes);
    setTexture(program, "stoneColors", firstUnit + 2, GL_TEXTURE_2D, stone.colors);
    setTexture(program, "stoneSlopes", firstUnit + 3, GL_TEXTURE_2D, stone.slopes);
}

void GroundTextures::use(GLuint program, int firstUnit, Look look) const
{
    setTexture(program, "sandRipples", firstUnit, GL_TEXTURE_2D, textures[0]);
    setTexture(program, "sandGrains", firstUnit + 1, GL_TEXTURE_2D, textures[1]);
    setTexture(program, "groundMap", firstUnit + 2, GL_TEXTURE_2D, textures[look == Look::Moon ? 3 : look == Look::Mountain ? 4 : 2]);
    setUniform(program, "groundReach", reach);
}

} // namespace engine
