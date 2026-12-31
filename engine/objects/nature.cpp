#include "engine/objects/nature.hpp"

#include "engine/core/empty_vertices.hpp"
#include "engine/core/shader.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/packed_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace engine
{

std::vector<std::string> natureShader(const std::vector<std::string>& files)
{
    std::vector<std::string> all = {"look.glsl", "ground.glsl", "sand.glsl", "terminal.glsl", "trees.glsl"};
    all.insert(all.end(), files.begin(), files.end());
    return all;
}

static const std::size_t maxTrees = 16;  // must match trees.glsl

// Texture unit 0 belongs to the image that rays are drawn into.
static const int firstTextureUnit = 1;

static const float shadowReach = 32.0f;  // units; the longest shadows end inside this

// Each entry of the list has four numbers, stored in the given format.
static void uploadNumbers(GLuint buffer, GLuint texture, GLenum format, const void* data,
                          std::size_t bytes)
{
    // A buffer texture lets shaders read a plain list of numbers.
    const std::size_t entrySize = format == GL_RGBA16UI ? 8 : 16;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &limit);
    if (bytes / entrySize > static_cast<std::size_t>(limit))
    {
        throw std::runtime_error("the trees are too detailed for this graphics card");
    }
    glBindBuffer(GL_TEXTURE_BUFFER, buffer);
    glBufferData(GL_TEXTURE_BUFFER, static_cast<GLsizeiptr>(bytes), data, GL_STATIC_DRAW);
    glBindTexture(GL_TEXTURE_BUFFER, texture);
    glTexBuffer(GL_TEXTURE_BUFFER, format, buffer);
}

Nature::Nature(const std::vector<Tree>& trees, const std::vector<TreeModel>& treeModels,
               const GroundTextures& sharedGround, Look ownLook)
    : ground(sharedGround),
      look(ownLook),
      placed(trees)
{
    if (placed.size() > maxTrees)
    {
        throw std::runtime_error("trees.glsl takes at most 16 trees");
    }

    // Join all models into one list, shifting their indices to match.
    std::vector<MeshVertex> vertices;
    std::vector<NodePair> nodes;
    std::vector<int> roots;
    for (const TreeModel& model : treeModels)
    {
        roots.push_back(packNodes(model, vertices.size() / 3, nodes));
        models.push_back({static_cast<GLint>(vertices.size()),
                          static_cast<GLsizei>(model.mesh.vertices.size()), model.crownCenter,
                          model.crownRadius, model.moldLight, model.kind, model.nodes.front().low, model.nodes.front().high});
        if (!model.mold.threads.empty())
        {
            models.back().mold.upload(model.mold);
        }
        vertices.insert(vertices.end(), model.mesh.vertices.begin(), model.mesh.vertices.end());
    }
    for (const Tree& tree : placed)
    {
        rootNodes.push_back(roots.at(static_cast<std::size_t>(tree.model)));
    }

    // What rays need of each triangle: a corner, and the way from there to the other two.
    std::vector<glm::vec4> edges;
    edges.reserve(vertices.size());
    for (std::size_t i = 0; i < vertices.size(); i += 3)
    {
        const glm::vec3& corner = vertices[i].position;
        edges.emplace_back(corner, 0.0f);
        edges.emplace_back(vertices[i + 1].position - corner, 0.0f);
        edges.emplace_back(vertices[i + 2].position - corner, 0.0f);
    }

    glActiveTexture(GL_TEXTURE0);
    glGenTextures(3, textures);
    glGenBuffers(3, buffers);
    uploadNumbers(buffers[0], textures[0], GL_RGBA32F, vertices.data(), vertices.size() * sizeof(MeshVertex));
    uploadNumbers(buffers[1], textures[1], GL_RGBA16UI, nodes.data(), nodes.size() * sizeof(NodePair));
    uploadNumbers(buffers[2], textures[2], GL_RGBA32F, edges.data(), edges.size() * sizeof(glm::vec4));

    // The same triangles, for drawing them the ordinary way.
    glGenVertexArrays(1, &vertexArray);
    glBindVertexArray(vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, normal)));
    glBindVertexArray(0);

    for (const Geometry geometry : {Geometry::Flat, Geometry::Hyperbolic})
    {
        Sunlight& light = sunlightIn(geometry);
        for (const Tree& tree : placed)
        {
            light.treeModels.push_back(placeOnFloor(geometry, glm::dvec3(tree.position)));
            light.treeFromWorld.emplace_back(inverseMovement(geometry, light.treeModels.back()));
        }
    }
}

void Nature::prepare(Geometry geometry)
{
    if (sunlightIn(geometry).shadow == 0)
    {
        makeShadow(geometry);
        makeTreeLight(geometry);
    }
}

GLuint Nature::loadLightProgram(const char* fragmentFile, Geometry geometry) const
{
    const GLuint program = loadProgram({"fullscreen.vert"}, natureShader({"space.glsl", fragmentFile}), look);
    use(program, geometry);
    setUniform(program, "sunDirection", lightDirection(look));
    return program;
}

void Nature::makeTreeLight(Geometry geometry)
{
    const EmptyVertices screen;

    // Every tree gets as many whole rows of the picture as its corners need.
    const int rowLength = 2048;
    std::vector<int> firstRows;
    int rows = 0;
    firstLights.clear();
    for (const Tree& tree : placed)
    {
        const Model& model = models[static_cast<std::size_t>(tree.model)];
        firstRows.push_back(rows);
        firstLights.push_back(rows * rowLength - model.firstVertex);
        rows += (model.vertexCount + rowLength - 1) / rowLength;
    }
    rows = std::max(rows, 1);

    GLuint picture = 0;
    GLuint framebuffer = 0;
    glGenRenderbuffers(1, &picture);
    glBindRenderbuffer(GL_RENDERBUFFER, picture);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_R8, rowLength, rows);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, picture);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot work out the light on the trees");
    }
    glDisable(GL_DEPTH_TEST);

    const GLuint program = loadLightProgram("tree_light.frag", geometry);
    setUniform(program, "rowLength", rowLength);
    for (std::size_t i = 0; i < placed.size(); ++i)
    {
        const Model& model = models[static_cast<std::size_t>(placed[i].model)];
        const glm::mat4 place(treeModels(geometry)[i]);
        setUniform(program, "tree", static_cast<GLint>(i));
        setUniform(program, "firstCorner", model.firstVertex);
        setUniform(program, "firstRow", firstRows[i]);
        setUniform(program, "model", place);
        glViewport(0, firstRows[i], rowLength, (model.vertexCount + rowLength - 1) / rowLength);
        screen.draw();
        glFinish();  // many short jobs, so that the desktop does not freeze
    }

    // Turn the picture into a plain list that shaders can look things up in.
    Sunlight& light = sunlightIn(geometry);
    glGenBuffers(1, &light.treeLightBuffer);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, light.treeLightBuffer);
    glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(rowLength) * rows, nullptr, GL_STATIC_DRAW);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, rowLength, rows, GL_RED, GL_UNSIGNED_BYTE, nullptr);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glGenTextures(1, &light.treeLight);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_BUFFER, light.treeLight);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_R8, light.treeLightBuffer);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteProgram(program);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(1, &picture);
}

void Nature::makeShadow(Geometry geometry)
{
    GLuint& shadow = sunlightIn(geometry).shadow;
    glGenTextures(1, &shadow);

    const int size = 2048;
    const int passes = look == Look::Lab ? 40 : 16;  // big lamps make softer shadows

    glBindTexture(GL_TEXTURE_2D, shadow);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, size, size, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shadow, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot draw the shadows of the trees");
    }

    const EmptyVertices screen;
    const GLuint program = loadLightProgram("shadow.frag", geometry);
    setUniform(program, "share", 1.0f / static_cast<float>(passes));
    glViewport(0, 0, size, size);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = 0; i < passes; ++i)
    {
        // Spread evenly over the sun's disc: the golden angle, and equal areas.
        const float part = (static_cast<float>(i) + 0.5f) / static_cast<float>(passes);
        setUniform(program, "turn", 2.39996f * static_cast<float>(i));
        setUniform(program, "radius", std::sqrt(part));
        screen.draw();
        glFinish();  // many short jobs, so that a slow card does not freeze the desktop
    }
    glDisable(GL_BLEND);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteProgram(program);
    glDeleteFramebuffers(1, &framebuffer);

    // Everything beyond the edge is in the sun.
    const float white[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadow);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, white);
}

Nature::~Nature()
{
    glDeleteVertexArrays(1, &vertexArray);
    glDeleteTextures(3, textures);
    glDeleteBuffers(3, buffers);
    for (const Sunlight* light : {&flatLight, &hyperbolicLight})
    {
        glDeleteTextures(1, &light->shadow);
        glDeleteTextures(1, &light->treeLight);
        glDeleteBuffers(1, &light->treeLightBuffer);
    }
}

void Nature::setScreen(GLuint picture, float button)
{
    screen = picture;
    buttonLight = button;
}

void Nature::use(GLuint program, Geometry geometry) const
{
    const Sunlight& light = sunlightIn(geometry);
    glUseProgram(program);
    int unit = firstTextureUnit;
    ground.use(program, unit);
    unit += GroundTextures::unitCount;
    setTexture(program, "treeTriangles", unit++, GL_TEXTURE_BUFFER, textures[0]);
    setTexture(program, "treeNodes", unit++, GL_TEXTURE_BUFFER, textures[1]);
    setTexture(program, "treeEdges", unit++, GL_TEXTURE_BUFFER, textures[2]);
    setTexture(program, "sandShadow", unit++, GL_TEXTURE_2D, light.shadow);
    setTexture(program, "treeLight", unit++, GL_TEXTURE_BUFFER, light.treeLight);
    setTexture(program, "screenPicture", unit++, GL_TEXTURE_2D, screen);
    setUniform(program, "screenIsOn", screen != 0);
    setUniform(program, "buttonLight", buttonLight);
    setUniform(program, "shadowReach", shadowReach);
    setUniform(program, "hyperbolic", geometry == Geometry::Hyperbolic);
    setUniform(program, "unitsPerRadius", unitsPerRadius(geometry));

    std::vector<glm::vec4> place;
    std::vector<glm::vec4> crown;
    std::vector<glm::vec3> color;
    std::vector<glm::vec2> turn;
    std::vector<glm::vec3> low;
    std::vector<glm::vec3> high;
    std::vector<float> glow;
    for (const Tree& tree : placed)
    {
        const Model& model = models[static_cast<std::size_t>(tree.model)];
        place.emplace_back(tree.position, tree.scale);
        crown.emplace_back(model.crownCenter, model.crownRadius);
        color.push_back(tree.leafColor);
        turn.emplace_back(std::cos(tree.yaw), std::sin(tree.yaw));
        low.push_back(model.low);
        high.push_back(model.high);
        glow.push_back(model.mold.isEmpty() ? 0.0f : model.moldLight);
    }
    setUniform(program, "treeCount", static_cast<int>(placed.size()));
    setUniforms(program, "treePlace", place);
    setUniforms(program, "treeCrown", crown);
    setUniforms(program, "treeLeafColor", color);
    setUniforms(program, "treeTurn", turn);
    setUniforms(program, "treeLow", low);
    setUniforms(program, "treeHigh", high);
    setUniforms(program, "treeRoot", rootNodes);
    setUniforms(program, "treeGlow", glow);
    setUniforms(program, "treeFirstLight", firstLights);
    setUniforms(program, "treeFromWorld", light.treeFromWorld);
}

void Nature::drawTree(std::size_t index) const
{
    const Model& model = models[static_cast<std::size_t>(placed[index].model)];
    glBindVertexArray(vertexArray);
    glDrawArrays(GL_TRIANGLES, model.firstVertex, model.vertexCount);
}

const MoldMesh& Nature::mold(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].mold;
}

const std::vector<Tree>& Nature::trees() const
{
    return placed;
}

TreeKind Nature::kind(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].kind;
}

glm::vec3 Nature::low(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].low;
}

glm::vec3 Nature::high(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].high;
}

Nature::Sunlight& Nature::sunlightIn(Geometry geometry)
{
    return geometry == Geometry::Flat ? flatLight : hyperbolicLight;
}

const Nature::Sunlight& Nature::sunlightIn(Geometry geometry) const
{
    return geometry == Geometry::Flat ? flatLight : hyperbolicLight;
}

const std::vector<glm::dmat4>& Nature::treeModels(Geometry geometry) const
{
    return sunlightIn(geometry).treeModels;
}

GLint Nature::firstLight(std::size_t index) const
{
    return firstLights[index];
}

} // namespace engine
