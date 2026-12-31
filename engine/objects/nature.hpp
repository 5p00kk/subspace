#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/ground.hpp"
#include "engine/objects/mold_mesh.hpp"
#include "engine/objects/sand_texture.hpp"
#include "engine/objects/tree_model.hpp"

#include <vector>

namespace engine
{

// The pictures of sand and the shape of the dunes, on the GPU.
class GroundTextures
{
public:
    GroundTextures(const SandTexture& ripples, const SandTexture& grains, const GroundMap& map);
    ~GroundTextures();
    GroundTextures(const GroundTextures&) = delete;
    GroundTextures& operator=(const GroundTextures&) = delete;

private:
    friend class Nature;
    GLuint textures[3] = {};  // ripples, grains, map
    float reach = 0.0f;
};

// Sand and trees for the pretty and ugly looks, on the GPU. Shared by both renderers.
class Nature
{
public:
    // "treeModels" are the trees to choose from. Keeps a reference to "ground", which must
    // live longer. The look decides where the light comes from.
    Nature(const std::vector<Tree>& trees, const std::vector<TreeModel>& treeModels,
           const GroundTextures& ground, Look look = Look::Pretty);
    ~Nature();
    Nature(const Nature&) = delete;
    Nature& operator=(const Nature&) = delete;

    // Works out the sunlight in one geometry, unless that is done. Needed before drawing in it.
    void prepare(Geometry geometry);

    // Give a program that contains sand.glsl or trees.glsl what it needs. Sunlight falls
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
        glm::vec3 low;  // box around it
        glm::vec3 high;
        MoldMesh mold = {};
    };

    // These trace many rays towards the sun once, so that drawing needs none.
    GLuint loadLightProgram(const char* fragmentFile, Geometry geometry) const;
    void makeShadow(Geometry geometry);
    void makeTreeLight(Geometry geometry);

    // The sunlight in one geometry.
    struct Sunlight
    {
        std::vector<glm::dmat4> treeModels;
        GLuint shadow = 0;  // on the floor
        GLuint treeLight = 0;
        GLuint treeLightBuffer = 0;
    };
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
};

} // namespace engine
