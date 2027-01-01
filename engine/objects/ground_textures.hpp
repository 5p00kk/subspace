#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/ground.hpp"
#include "engine/objects/sand_texture.hpp"

namespace engine
{

// The pictures of sand, the shape of the dunes and the light in the cave, on the GPU.
class GroundTextures
{
public:
    GroundTextures(const SandTexture& ripples, const SandTexture& grains, const GroundMap& map);
    ~GroundTextures();
    GroundTextures(const GroundTextures&) = delete;
    GroundTextures& operator=(const GroundTextures&) = delete;

    // Give the selected program what sand.glsl needs. Takes this many texture units.
    static constexpr int unitCount = 5;
    void use(GLuint program, int firstUnit) const;

private:
    GLuint textures[unitCount] = {};  // ripples, grains, map, the hole in the cave's roof, and its rock
    float reach = 0.0f;
};

} // namespace engine
