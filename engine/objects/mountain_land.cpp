#include "engine/objects/mountain_land.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/shader.hpp"
#include "engine/core/uniforms.hpp"

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace engine
{

static std::size_t indexOf(Geometry geometry)
{
    return geometry == Geometry::Flat ? 0 : 1;
}

MountainLand::MountainLand(const MountainMeshes& meshes, const std::vector<float>& cloudMap)
    : ground(uploadMesh(meshes.land)),
      standing{uploadMesh(meshes.things), uploadMesh(meshes.curvedThings)},
      far(uploadMesh(meshes.peaks))
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &clouds);
    glBindTexture(GL_TEXTURE_2D, clouds);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, cloudMapSize, cloudMapSize, 0, GL_RED, GL_FLOAT, cloudMap.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    mandala = paint("mandala.frag", 6.0f);  // as in mountain_place.glsl
    court = paint("court.frag", 11.0f);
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
    for (const Painting& painting : {mandala, court})
    {
        glDeleteTextures(1, &painting.colors);
        glDeleteTextures(1, &painting.slopes);
    }
}

// Runs a shader for every pixel of some textures.
static void fill(const std::vector<std::string>& files, const std::vector<GLuint>& targets, int size, const std::function<void(GLuint)>& prepare)
{
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    std::vector<GLenum> all;
    for (const GLuint target : targets)
    {
        all.push_back(static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + all.size()));
        glFramebufferTexture2D(GL_FRAMEBUFFER, all.back(), GL_TEXTURE_2D, target, 0);
    }
    glDrawBuffers(static_cast<GLsizei>(all.size()), all.data());
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot paint " + files.back());
    }
    glViewport(0, 0, size, size);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    const GLuint program = loadProgram({"fullscreen.vert"}, files, Look::Mountain);
    glUseProgram(program);
    prepare(program);
    const EmptyVertices screen;
    screen.draw();
    glUseProgram(0);
    glDeleteProgram(program);
    bindDrawTarget();
    glDeleteFramebuffers(1, &framebuffer);
}

MountainLand::Painting MountainLand::paint(const char* file, float reach) const
{
    const int size = 4096;
    const auto makeTexture = [](GLenum format, GLenum channels)
    {
        GLuint texture = 0;
        glGenTextures(1, &texture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(format), size, size, 0, channels, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return texture;
    };
    const Painting painting = {makeTexture(GL_RGBA8, GL_RGBA), makeTexture(GL_RG16F, GL_RG)};
    const GLuint heights = makeTexture(GL_R16F, GL_RED);
    fill({"look.glsl", "moon_noise.glsl", "mountain_place.glsl", file}, {painting.colors, heights}, size, [this](GLuint program)
    {
        noise.use(program, 1);
    });
    fill({"slopes.frag"}, {painting.slopes}, size, [heights, reach](GLuint program)
    {
        setTexture(program, "heights", 1, GL_TEXTURE_2D, heights);
        setUniform(program, "reach", reach);
    });
    glDeleteTextures(1, &heights);

    for (const GLuint texture : {painting.colors, painting.slopes})
    {
        glBindTexture(GL_TEXTURE_2D, texture);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        if (glfwExtensionSupported("GL_EXT_texture_filter_anisotropic"))
        {
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.0f);  // we see it from the side
        }
    }
    return painting;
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
