#include "engine/core/mesh.hpp"

#include <cstddef>

namespace engine
{

void Mesh::draw() const
{
    glBindVertexArray(vertexArray);
    glDrawArrays(primitive, 0, vertexCount);
}

Mesh uploadMesh(const std::vector<Vertex>& vertices, GLenum primitive)
{
    Mesh mesh;
    mesh.primitive = primitive;
    mesh.vertexCount = static_cast<GLsizei>(vertices.size());

    glGenVertexArrays(1, &mesh.vertexArray);
    glGenBuffers(1, &mesh.vertexBuffer);

    glBindVertexArray(mesh.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.data(), GL_STATIC_DRAW);

    // Describe the Vertex layout. The numbers match "layout(location = N)" in the shader.
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, color)));

    glBindVertexArray(0);
    return mesh;
}

void destroyMesh(Mesh& mesh)
{
    glDeleteBuffers(1, &mesh.vertexBuffer);
    glDeleteVertexArrays(1, &mesh.vertexArray);
    mesh = {};
}

std::vector<Vertex> makeBox(Geometry geometry, const Box& box)
{
    struct Face
    {
        glm::vec3 normal;
        glm::vec3 right;
    };

    // Same order as Box::faceColors.
    const Face faces[] = {
        {{1, 0, 0}, {0, 0, -1}},  // +X
        {{-1, 0, 0}, {0, 0, 1}},  // -X
        {{0, 1, 0}, {1, 0, 0}},   // +Y
        {{0, -1, 0}, {1, 0, 0}},  // -Y
        {{0, 0, 1}, {1, 0, 0}},   // +Z
        {{0, 0, -1}, {-1, 0, 0}}, // -Z
    };

    const auto corner = [geometry, &box](const glm::vec3& direction)
    {
        return glm::vec4(pointAt(geometry, glm::dvec3(direction * box.size * 0.5f)));
    };

    std::vector<Vertex> vertices;
    for (std::size_t i = 0; i < box.faceColors.size(); ++i)
    {
        const Face& face = faces[i];
        const glm::vec3 color = box.faceColors[i];
        const glm::vec3 up = glm::cross(face.normal, face.right);
        const Vertex a{corner(face.normal - face.right - up), color};
        const Vertex b{corner(face.normal + face.right - up), color};
        const Vertex c{corner(face.normal + face.right + up), color};
        const Vertex d{corner(face.normal - face.right + up), color};

        // Two triangles per face, counter-clockwise seen from outside.
        vertices.insert(vertices.end(), {a, b, c, a, c, d});
    }
    return vertices;
}

} // namespace engine
