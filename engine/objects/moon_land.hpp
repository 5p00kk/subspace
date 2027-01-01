#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/moon.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// What the sun sees of the moon look: everything else is in the shadow. Nothing
// there moves, so it is made once. See moon_shadow.glsl.
struct SunMap
{
    GLuint texture = 0;
    GLuint noise = 0;  // the cube in moon_noise.glsl, for other things than the ground
    glm::mat3 frame{1.0f};  // world -> across, up and towards the sun
};

// The ground and the stones of the moon look, on the GPU.
class MoonLand
{
public:
    explicit MoonLand(const MoonMeshes& meshes);
    ~MoonLand();
    MoonLand(const MoonLand&) = delete;
    MoonLand& operator=(const MoonLand&) = delete;

    struct Stone
    {
        Mesh mesh;
        glm::dmat4 model[2];  // in flat and hyperbolic space
        int seed;
        float away;    // from the middle of the world
        float height;
        float size;    // of a ball around all of it
    };
    const std::vector<Stone>& stones() const;
    const Mesh& ground() const;  // these two go around the middle of the world
    const Mesh& rubble() const;
    const SunMap& sunMap(Geometry geometry);  // made when it is first needed

    // Gives the selected program what moon_noise.glsl needs. Takes two texture units.
    void useNoise(GLuint program, int firstUnit) const;

private:
    void drawSunMap(Geometry geometry, SunMap& sun);

    std::vector<Stone> placed;
    Mesh land;
    Mesh loose;
    SunMap sunMaps[2];
    GLuint noise[2] = {};
};

} // namespace engine
