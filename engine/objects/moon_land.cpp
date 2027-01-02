#include "engine/objects/moon_land.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/objects/moon.hpp"

#include <algorithm>

namespace engine
{

static std::size_t indexOf(Geometry geometry)
{
    return geometry == Geometry::Flat ? 0 : 1;
}

MoonLand::MoonLand(const MoonMeshes& meshes, const NoiseTextures& sharedNoise)
    : land(uploadMesh(meshes.land)),
      loose(uploadMesh(meshes.rubble)),
      noise(sharedNoise)
{
    for (std::size_t i = 0; i < meshes.stones.size(); ++i)
    {
        const MoonStone& stone = moonStones()[i];
        placed.push_back({uploadMesh(meshes.stones[i]), {}, stone.seed, glm::length(stone.middle), stone.height, 0.5f * stone.height + 1.5f * std::max(stone.foot, stone.cap) + 1.0f});
        for (const Geometry geometry : {Geometry::Flat, Geometry::Hyperbolic})
        {
            placed.back().model[indexOf(geometry)] = placeOnFloor(geometry, glm::dvec3(stone.middle.x, groundBelow(stone), stone.middle.y));
        }
    }
}

void MoonLand::useNoise(GLuint program, int firstUnit) const
{
    noise.use(program, firstUnit);
}

MoonLand::~MoonLand()
{
    for (Stone& stone : placed)
    {
        destroyMesh(stone.mesh);
    }
    destroyMesh(land);
    destroyMesh(loose);
    for (const SunMap& sun : sunMaps)
    {
        glDeleteTextures(1, &sun.texture);
    }
}

void MoonLand::drawSunMap(Geometry geometry, SunMap& sun)
{
    sun = makeSunMap(Look::Moon, [&](GLuint program)
    {
        setUniform(program, "hyperbolic", geometry == Geometry::Hyperbolic);
        setUniform(program, "unitsPerRadius", unitsPerRadius(geometry));
        setUniform(program, "stands", false);

        // In hyperbolic space light spreads out. A stone far away would darken everything here, although
        // it hides only a tiny part of the sun.
        const float mostAway = 21.0f;
        setUniform(program, "mostAway", 9.0f);  // for bumps of the ground even less
        land.draw();
        loose.draw();
        setUniform(program, "stands", true);
        for (const Stone& stone : placed)
        {
            if (geometry == Geometry::Hyperbolic && stone.away > mostAway)
            {
                continue;
            }
            setUniform(program, "model", glm::mat4(stone.model[indexOf(geometry)]));
            stone.mesh.draw();
        }
    });
}

const std::vector<MoonLand::Stone>& MoonLand::stones() const
{
    return placed;
}

const Mesh& MoonLand::ground() const
{
    return land;
}

const Mesh& MoonLand::rubble() const
{
    return loose;
}

const SunMap& MoonLand::sunMap(Geometry geometry)
{
    SunMap& sun = sunMaps[indexOf(geometry)];
    if (sun.texture == 0)
    {
        drawSunMap(geometry, sun);
    }
    sun.noise = noise.cube();
    return sun;
}

} // namespace engine
