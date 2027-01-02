#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/moon.hpp"
#include "engine/objects/sun_map.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// The ground and the stones of the moon look, on the GPU.
class MoonLand
{
public:
    // Keeps a reference to the noise.
    MoonLand(const MoonMeshes& meshes, const NoiseTextures& noise);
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
    const NoiseTextures& noise;
};

} // namespace engine
