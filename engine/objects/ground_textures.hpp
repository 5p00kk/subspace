#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/ground.hpp"
#include "engine/objects/sand_texture.hpp"

namespace engine
{

// The pictures of sand, the shape of the dunes and craters, and the light in the cave, on the GPU.
class GroundTextures
{
public:
    GroundTextures(const SandTexture& ripples, const SandTexture& grains, const GroundMap& dunes, const GroundMap& craters);
    ~GroundTextures();
    GroundTextures(const GroundTextures&) = delete;
    GroundTextures& operator=(const GroundTextures&) = delete;

    // Give the selected program what sand.glsl needs in a look. Takes this many texture units.
    static constexpr int unitCount = 5;
    void use(GLuint program, int firstUnit, Look look) const;

private:
    // Ripples, grains, dunes, the hole in the cave's roof, its rock, and the craters, which take
    // the place of the dunes.
    static constexpr int textureCount = unitCount + 1;
    GLuint textures[textureCount] = {};
    float reach = 0.0f;
};

} // namespace engine
