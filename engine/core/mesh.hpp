#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/box.hpp"
#include "engine/core/mesh_data.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

struct Vertex
{
    glm::vec4 position;  // see geometry.hpp for what w means
    glm::vec3 color;     // solid floor tiles keep the position on the tile here
};

// Handles to vertex data that lives on the GPU.
struct Mesh
{
    GLuint vertexArray = 0;
    GLuint vertexBuffer = 0;
    GLuint boneBuffer = 0;   // 0 if it never bends
    GLuint indexBuffer = 0;  // 0 if the vertices simply follow each other
    GLsizei vertexCount = 0;  // or how many indices
    GLenum primitive = GL_TRIANGLES;

    void draw() const;
};

Mesh uploadMesh(const std::vector<Vertex>& vertices, GLenum primitive = GL_TRIANGLES);

// Attributes 0 to 3: (position, v), (normal, u), bones, weights.
Mesh uploadMesh(const MeshData& data);
void destroyMesh(Mesh& mesh);

// The box's shape and colours, centred on the origin (its position is ignored).
std::vector<Vertex> makeBox(Geometry geometry, const Box& box);

} // namespace engine
