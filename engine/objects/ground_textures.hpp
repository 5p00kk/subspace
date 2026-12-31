#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/ground.hpp"
#include "engine/objects/sand_texture.hpp"

namespace engine
{

// The pictures of sand and the shape of the dunes, on the GPU.
class GroundTextures
{
public:
    GroundTextures(const SandTexture& ripples, const SandTexture& grains, const GroundMap& map);
    ~GroundTextures();
    GroundTextures(const GroundTextures&) = delete;
    GroundTextures& operator=(const GroundTextures&) = delete;

    // Give the selected program what sand.glsl needs. Takes this many texture units.
    static constexpr int unitCount = 3;
    void use(GLuint program, int firstUnit) const;

private:
    GLuint textures[unitCount] = {};  // ripples, grains, map
    float reach = 0.0f;
};

} // namespace engine
