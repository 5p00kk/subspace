#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/ground_textures.hpp"
#include "engine/objects/line_mesh.hpp"
#include "engine/objects/mold_mesh.hpp"
#include "engine/objects/moon_land.hpp"
#include "engine/objects/terminal.hpp"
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
           GroundTextures& ground, Look look);
    ~Nature();
    Nature(const Nature&) = delete;
    Nature& operator=(const Nature&) = delete;

    // Works out the sunlight in one geometry, unless that is done. Needed before drawing in it.
    void prepare(Geometry geometry);

    // Does a small part of that work, for every frame while something else is still shown. Returns
    // whether nothing is left to do.
    bool prepareABit(Geometry geometry);

    // Whether there are terminals. Shadows without them, or with them again, are worked out bit
    // by bit in the next few calls of prepare(). Call this before it.
    void showTerminals(bool show);

    void setTerminals(const TerminalState& state);
    const TerminalState& terminalState() const;

    // See RenderSettings.
    void setOutage(float amount);

    // Select a program made with natureShader(), and give it what it needs. Sunlight falls
    // differently in each geometry; bent light uses the flat one.
    void use(GLuint program, Geometry geometry) const;

    // Where each tree stands: from its own place to the world.
    const std::vector<glm::dmat4>& treeModels(Geometry geometry) const;

    // Where a tree's part of the "treeLight" list starts, minus its first corner.
    GLint firstLight(std::size_t index) const;

    // Shadows of everything that is not a tree, only in the moon and mountain looks. Stays yours.
    void setSunMap(const SunMap& map);

    // Where light falls through the clouds, only in the jungle look: see CloudBreaks. Stays yours.
    void setBreaks(GLuint map, const glm::vec3& eyePlace);

    // For programs that need nothing else from here.
    void useBreaks(GLuint program, int unit) const;

    // Draw one tree's triangles with the current program.
    void drawTree(std::size_t index) const;

    // Empty if the tree is not mold.
    const MoldMesh& mold(std::size_t index) const;

    // Empty in all but the glitch look.
    const LineMesh& drawing(std::size_t index) const;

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
        LineMesh drawing = {};
    };

    // These trace many rays towards the sun once, so that drawing needs none.
    GLuint loadLightProgram(const char* fragmentFile, Geometry geometry) const;
    int shadowPasses() const;
    void beginShadow(Geometry geometry);
    void continueShadow(Geometry geometry, int passes);
    void makeTreeLight(Geometry geometry);

    // A shadow that is not finished yet.
    struct ShadowWork
    {
        GLuint shadow = 0;  // 0 if there is nothing to do
        GLuint framebuffer = 0;
        GLuint program = 0;
        int done = 0;  // passes
    };
    static void drop(ShadowWork& work);

    // Where the trees stand and what the sun reaches, in one geometry.
    struct Sunlight
    {
        std::vector<glm::dmat4> treeModels;    // each tree's own place -> world
        std::vector<glm::mat4> treeFromWorld;  // and back
        GLuint shadow = 0;  // on the floor
        bool withTerminals = true;  // that one, or the one being made
        ShadowWork work;
        GLuint treeLight = 0;
        GLuint treeLightBuffer = 0;
    };
    Sunlight& sunlightIn(Geometry geometry);
    const Sunlight& sunlightIn(Geometry geometry) const;

    const GroundTextures& ground;
    Look look;
    std::vector<Tree> placed;
    std::vector<float> heights;  // of their feet
    bool terminalsShown = true;
    std::vector<int> rootNodes;  // of each tree, packed as in packNodes()
    std::vector<Model> models;
    std::vector<GLint> firstLights;
    Sunlight flatLight;
    Sunlight hyperbolicLight;
    GLuint textures[3] = {};  // triangles, nodes, edges
    GLuint buffers[3] = {};
    GLuint vertexArray = 0;
    TerminalState terminals;
    SunMap sunMap;
    GLuint breakMap = 0;
    glm::vec3 eyePlace{0.0f};
    float outage = 0.0f;
};

} // namespace engine
