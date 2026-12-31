#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/ground_textures.hpp"
#include "engine/objects/mold_mesh.hpp"
#include "engine/objects/tree_model.hpp"

#include <string>
#include <vector>

namespace engine
{

// Files for a fragment shader that knows the ground and the trees, followed by its own.
std::vector<std::string> natureShader(const std::vector<std::string>& files);

// The ground and the trees for all but the simple look, on the GPU. Shared by both renderers.
class Nature
{
public:
    // "treeModels" are the trees to choose from. Keeps a reference to "ground", which must
    // live longer. The look decides where the light comes from.
    Nature(const std::vector<Tree>& trees, const std::vector<TreeModel>& treeModels,
           const GroundTextures& ground, Look look);
    ~Nature();
    Nature(const Nature&) = delete;
    Nature& operator=(const Nature&) = delete;

    // Works out the sunlight in one geometry, unless that is done. Needed before drawing in it.
    void prepare(Geometry geometry);

    // What is on the screens of terminals, and how brightly their buttons shine.
    void setScreen(GLuint picture, float button);

    // Select a program made with natureShader(), and give it what it needs. Sunlight falls
    // differently in each geometry; bent light uses the flat one.
    void use(GLuint program, Geometry geometry) const;

    // Where each tree stands: from its own place to the world.
    const std::vector<glm::dmat4>& treeModels(Geometry geometry) const;

    // Where a tree's part of the "treeLight" list starts, minus its first corner.
    GLint firstLight(std::size_t index) const;

    // Draw one tree's triangles with the current program.
    void drawTree(std::size_t index) const;

    // Empty if the tree is not mold.
    const MoldMesh& mold(std::size_t index) const;

    TreeKind kind(std::size_t index) const;

    const std::vector<Tree>& trees() const;

    // The box around a tree, in its own frame and before it is turned and scaled.
    glm::vec3 low(std::size_t index) const;
    glm::vec3 high(std::size_t index) const;

private:
    struct Model
    {
        GLint firstVertex;
        GLsizei vertexCount;
        glm::vec3 crownCenter;
        float crownRadius;
        float moldLight;
        TreeKind kind;
        glm::vec3 low;  // box around it
        glm::vec3 high;
        MoldMesh mold = {};
    };

    // These trace many rays towards the sun once, so that drawing needs none.
    GLuint loadLightProgram(const char* fragmentFile, Geometry geometry) const;
    void makeShadow(Geometry geometry);
    void makeTreeLight(Geometry geometry);

    // Where the trees stand and what the sun reaches, in one geometry.
    struct Sunlight
    {
        std::vector<glm::dmat4> treeModels;    // each tree's own place -> world
        std::vector<glm::mat4> treeFromWorld;  // and back
        GLuint shadow = 0;  // on the floor
        GLuint treeLight = 0;
        GLuint treeLightBuffer = 0;
    };
    Sunlight& sunlightIn(Geometry geometry);
    const Sunlight& sunlightIn(Geometry geometry) const;

    const GroundTextures& ground;
    Look look;
    std::vector<Tree> placed;
    std::vector<int> rootNodes;  // of each tree, packed as in packNodes()
    std::vector<Model> models;
    std::vector<GLint> firstLights;
    Sunlight flatLight;
    Sunlight hyperbolicLight;
    GLuint textures[3] = {};  // triangles, nodes, edges
    GLuint buffers[3] = {};
    GLuint vertexArray = 0;
    GLuint screen = 0;
    float buttonLight = 0.0f;
};

} // namespace engine
