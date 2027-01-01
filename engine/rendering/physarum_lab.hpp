#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Linear light, for the places without any mold, and what is added where there is some and where there is most.
struct MoldColor
{
    glm::vec3 empty{0.0f};
    glm::vec3 some{1.0f};
    glm::vec3 most{0.0f};
};

// A dim room without windows. A slime mold lives on the big screen ahead, along -z, which gives most of
// the light, and an old computer controls it. Only in flat space, in units.
class PhysarumLab
{
public:
    PhysarumLab();
    ~PhysarumLab();
    PhysarumLab(const PhysarumLab&) = delete;
    PhysarumLab& operator=(const PhysarumLab&) = delete;

    static constexpr float screenShape = 1.6f;  // how wide it is compared to its height

    // Where the computer stands, see terminal.hpp for how to use it.
    static Tree computer();

    // "mold" is what the big screen shows, see Physarum::picture(), and "computerScreen" the small one. Only the green
    // of that counts. Both need mipmaps.
    void draw(const Camera& camera, GLuint mold, const MoldColor& color, GLuint computerScreen, int width, int height);

    // The nearest place where we can walk.
    static glm::dvec2 walkable(glm::dvec2 place);

private:
    LookProgram programs;
    LookProgram computerPrograms;
    Mesh computerMesh;
    EmptyVertices emptyVertices;
};

} // namespace engine
