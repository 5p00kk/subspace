#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

#include <functional>
#include <vector>

namespace engine
{

// What the sun sees of a place: everything else is in the shadow. Nothing there moves, so it is
// made once. See moon_shadow.glsl.
struct SunMap
{
    GLuint texture = 0;
    GLuint noise = 0;  // the cube in moon_noise.glsl, for other things than the ground
    glm::mat3 frame{1.0f};  // world -> across, up and towards the sun
};

// Draws one. "drawAll" gets the selected program, see moon_caster.vert. The texture is yours, and
// "noise" is left empty.
SunMap makeSunMap(Look look, const std::function<void(GLuint)>& drawAll);

// The noise for moon_noise.glsl: how high it is, and how steep along each axis. Takes a moment, so make it on another thread.
struct NoiseMaps
{
    std::vector<glm::vec4> flat;
    std::vector<glm::vec4> cube;
};
NoiseMaps makeNoiseMaps();

// The same on the GPU.
class NoiseTextures
{
public:
    explicit NoiseTextures(const NoiseMaps& maps);
    ~NoiseTextures();
    NoiseTextures(const NoiseTextures&) = delete;
    NoiseTextures& operator=(const NoiseTextures&) = delete;

    // Takes two texture units.
    void use(GLuint program, int firstUnit) const;

    GLuint cube() const;

private:
    GLuint textures[2] = {};
};

} // namespace engine
