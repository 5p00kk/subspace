#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace engine
{

// A dim room without windows. A slime mold lives on the big screen ahead, along -z, which gives most of
// the light, and an old computer controls it. Only in flat space, in units.
class PhysarumLab
{
public:
    PhysarumLab();
    ~PhysarumLab();
    PhysarumLab(const PhysarumLab&) = delete;
    PhysarumLab& operator=(const PhysarumLab&) = delete;

    // How many cells the screen shows. They are square.
    static constexpr int screenWidth = 768;
    static constexpr int screenHeight = 480;

    // A byte for each of them, from the lowest row up.
    void show(const std::vector<std::uint8_t>& picture);

    // The same as a texture.
    GLuint picture() const;

    // Where the computer stands, see terminal.hpp for how to use it.
    static Tree computer();

    // "computerScreen" needs mipmaps, and only its green counts.
    void draw(const Camera& camera, GLuint computerScreen, int width, int height);

    // The nearest place where we can walk.
    static glm::dvec2 walkable(glm::dvec2 place);

private:
    LookProgram programs;
    LookProgram computerPrograms;
    Mesh computerMesh;
    EmptyVertices emptyVertices;
    GLuint texture = 0;
};

} // namespace engine
