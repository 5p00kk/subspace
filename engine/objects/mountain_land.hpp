#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/mesh.hpp"
#include "engine/core/painting.hpp"
#include "engine/objects/mountain.hpp"
#include "engine/objects/sun_map.hpp"

namespace engine
{

// The mountain look on the GPU: all that stands there, the mandala and the clouds.
class MountainLand
{
public:
    // Keeps a reference to the noise. Call paintABit() until it is done before anything is drawn.
    MountainLand(const MountainMeshes& meshes, const std::vector<float>& cloudMap, const NoiseTextures& noise);
    ~MountainLand();
    MountainLand(const MountainLand&) = delete;
    MountainLand& operator=(const MountainLand&) = delete;

    // Makes one of the two paintings. Returns false if it did, and true once there is nothing left to do.
    bool paintABit();

    const Mesh& land() const;
    const Mesh& things(Geometry geometry) const;
    const Mesh& peaks() const;
    const SunMap& sunMap(Geometry geometry);  // made when it is first needed

    // Gives the selected program the noise, the clouds and the paintings. Takes seven texture units.
    void use(GLuint program, int firstUnit) const;

private:
    // Something that is worked out once, because it has far too many small parts for every frame.
    Painting paint(const char* file, float reach) const;

    Mesh ground;
    Mesh standing[2];  // in flat and hyperbolic space
    Mesh far;
    SunMap sunMaps[2];
    const NoiseTextures& noise;
    GLuint clouds = 0;
    Painting mandala;
    Painting court;  // the stones around it
};

} // namespace engine
