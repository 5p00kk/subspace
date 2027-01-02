#include "engine/objects/mountain_land.hpp"

#include "engine/core/uniforms.hpp"

namespace engine
{

static std::size_t indexOf(Geometry geometry)
{
    return geometry == Geometry::Flat ? 0 : 1;
}

MountainLand::MountainLand(const MountainMeshes& meshes, const std::vector<float>& cloudMap, const NoiseTextures& sharedNoise)
    : ground(uploadMesh(meshes.land)),
      standing{uploadMesh(meshes.things), uploadMesh(meshes.curvedThings)},
      far(uploadMesh(meshes.peaks)),
      noise(sharedNoise)
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &clouds);
    glBindTexture(GL_TEXTURE_2D, clouds);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, cloudMapSize, cloudMapSize, 0, GL_RED, GL_FLOAT, cloudMap.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
}

bool MountainLand::paintABit()
{
    if (mandala.colors == 0)
    {
        mandala = paint("mandala.frag", 6.0f);  // as in mountain_place.glsl
        return false;
    }
    if (court.colors == 0)
    {
        court = paint("court.frag", 11.0f);
        return false;
    }
    return true;
}

MountainLand::~MountainLand()
{
    for (Mesh* mesh : {&ground, &standing[0], &standing[1], &far})
    {
        destroyMesh(*mesh);
    }
    for (const SunMap& sun : sunMaps)
    {
        glDeleteTextures(1, &sun.texture);
    }
    glDeleteTextures(1, &clouds);
    destroyPainting(mandala);
    destroyPainting(court);
}

Painting MountainLand::paint(const char* file, float reach) const
{
    return makePainting({"look.glsl", "moon_noise.glsl", "mountain_place.glsl", file}, Look::Mountain, 4096, reach, [this](GLuint program)
    {
        noise.use(program, 1);
    });
}

const Mesh& MountainLand::land() const
{
    return ground;
}

const Mesh& MountainLand::things(Geometry geometry) const
{
    return standing[indexOf(geometry)];
}

const Mesh& MountainLand::peaks() const
{
    return far;
}

const SunMap& MountainLand::sunMap(Geometry geometry)
{
    SunMap& sun = sunMaps[indexOf(geometry)];
    if (sun.texture == 0)
    {
        sun = makeSunMap(Look::Mountain, [&](GLuint program)
        {
            setUniform(program, "hyperbolic", geometry == Geometry::Hyperbolic);
            setUniform(program, "unitsPerRadius", unitsPerRadius(geometry));
            setUniform(program, "stands", false);
            setUniform(program, "mostAway", 17.0f);  // the edge is so far away there that it hides nothing
            ground.draw();
            things(geometry).draw();
        });
        sun.noise = noise.cube();
    }
    return sun;
}

void MountainLand::use(GLuint program, int firstUnit) const
{
    noise.use(program, firstUnit);
    setTexture(program, "cloudMap", firstUnit + 2, GL_TEXTURE_2D, clouds);
    setTexture(program, "mandalaColors", firstUnit + 3, GL_TEXTURE_2D, mandala.colors);
    setTexture(program, "mandalaSlopes", firstUnit + 4, GL_TEXTURE_2D, mandala.slopes);
    setTexture(program, "courtColors", firstUnit + 5, GL_TEXTURE_2D, court.colors);
    setTexture(program, "courtSlopes", firstUnit + 6, GL_TEXTURE_2D, court.slopes);
}

} // namespace engine
