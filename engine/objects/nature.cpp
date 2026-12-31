#include "engine/objects/nature.hpp"

#include "engine/core/look.hpp"
#include "engine/core/shader.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace engine
{

static const std::size_t maxTrees = 16;  // must match trees.glsl

// Texture unit 0 belongs to the image that rays are drawn into.
static const int firstTextureUnit = 1;

static const float shadowReach = 32.0f;  // units; the longest shadows end inside this

static void uploadSand(GLuint texture, const SandTexture& sand)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sand.size, sand.size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 sand.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Keeps the sand sharp when seen at a shallow angle.
    if (glfwExtensionSupported("GL_EXT_texture_filter_anisotropic"))
    {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.0f);
    }
}

// The two children of a node, made small, because reading them is most of the work of
// following a ray. Shaders read this as four entries of four numbers.
struct NodePair
{
    std::uint16_t lowA[3];
    std::uint16_t highA[3];
    std::uint16_t lowB[3];
    std::uint16_t highB[3];
    std::uint16_t inA[2];  // what is in it: the lower and upper half of one number
    std::uint16_t inB[2];
};
static_assert(sizeof(NodePair) == 32);

// What is in a node as one number: 4 * first triangle + number of triangles, or 4 * the
// pair of its children. A node holds at most three triangles, see mesh_data.hpp.
static std::uint32_t contentsOf(const RayNode& node, std::size_t firstTriangle, std::size_t firstPair)
{
    const std::size_t first = static_cast<std::size_t>(node.first);
    const std::size_t count = static_cast<std::size_t>(node.count);
    return static_cast<std::uint32_t>(count > 0 ? 4 * (firstTriangle + first) + count
                                                : 4 * (firstPair + (first - 1) / 2));
}

// Positions become whole numbers from 0 to 65535 across the tree. Boxes are rounded
// outwards, so that they never lose a leaf.
static void packNodes(const TreeModel& model, std::size_t firstTriangle, std::vector<NodePair>& pairs)
{
    const std::size_t firstPair = pairs.size();
    const glm::vec3 origin = model.nodes.front().low;
    const glm::vec3 scale = 65535.0f / (model.nodes.front().high - origin);
    const auto packBox = [&](const RayNode& node, std::uint16_t* low, std::uint16_t* high)
    {
        for (int axis = 0; axis < 3; ++axis)
        {
            const float from = std::floor((node.low[axis] - origin[axis]) * scale[axis]) - 1.0f;
            const float to = std::ceil((node.high[axis] - origin[axis]) * scale[axis]) + 1.0f;
            low[axis] = static_cast<std::uint16_t>(std::clamp(from, 0.0f, 65535.0f));
            high[axis] = static_cast<std::uint16_t>(std::clamp(to, 0.0f, 65535.0f));
        }
    };

    // The first node is the whole tree. After it, the children always come in pairs.
    for (std::size_t i = 1; i + 1 < model.nodes.size(); i += 2)
    {
        NodePair pair;
        packBox(model.nodes[i], pair.lowA, pair.highA);
        packBox(model.nodes[i + 1], pair.lowB, pair.highB);
        const std::uint32_t inA = contentsOf(model.nodes[i], firstTriangle, firstPair);
        const std::uint32_t inB = contentsOf(model.nodes[i + 1], firstTriangle, firstPair);
        pair.inA[0] = static_cast<std::uint16_t>(inA & 0xFFFFu);
        pair.inA[1] = static_cast<std::uint16_t>(inA >> 16);
        pair.inB[0] = static_cast<std::uint16_t>(inB & 0xFFFFu);
        pair.inB[1] = static_cast<std::uint16_t>(inB >> 16);
        pairs.push_back(pair);
    }
}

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

GroundTextures::GroundTextures(const SandTexture& ripples, const SandTexture& grains,
                               const GroundMap& map)
    : reach(map.reach)
{
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(3, textures);
    uploadSand(textures[0], ripples);
    uploadSand(textures[1], grains);
    glBindTexture(GL_TEXTURE_2D, textures[2]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, map.size, map.size, 0, GL_RGB, GL_FLOAT,
                 map.cells.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

GroundTextures::~GroundTextures()
{
    glDeleteTextures(3, textures);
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
        roots.push_back(static_cast<int>(contentsOf(model.nodes.front(), vertices.size() / 3, nodes.size())));
        packNodes(model, vertices.size() / 3, nodes);
        models.push_back({static_cast<GLint>(vertices.size()),
                          static_cast<GLsizei>(model.mesh.vertices.size()), model.crownCenter,
                          model.crownRadius, model.nodes.front().low, model.nodes.front().high});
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

    glActiveTexture(GL_TEXTURE0);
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
        std::vector<glm::dmat4>& standing =
            (geometry == Geometry::Flat ? flatLight : hyperbolicLight).treeModels;
        for (const Tree& tree : placed)
        {
            // Along the floor first, then straight up.
            const glm::dvec3 place(tree.position);
            standing.push_back(translation(geometry, glm::dvec3(place.x, 0.0, place.z)) *
                               translation(geometry, glm::dvec3(0.0, place.y, 0.0)));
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
    const GLuint program =
        loadProgram({"fullscreen.vert"}, {"look.glsl", "ground.glsl", "sand.glsl", "trees.glsl",
                                          "desert.glsl", fragmentFile}, look);
    use(program, geometry);
    const glm::vec3 light = lightDirection(look);
    const bool hyperbolic = geometry == Geometry::Hyperbolic;
    std::vector<glm::mat4> treeFromWorld;
    for (const glm::dmat4& model : treeModels(geometry))
    {
        treeFromWorld.push_back(glm::mat4(inverseMovement(geometry, model)));
    }
    glUniformMatrix4fv(glGetUniformLocation(program, "treeFromWorld"),
                       static_cast<GLsizei>(treeFromWorld.size()), GL_FALSE,
                       reinterpret_cast<const float*>(treeFromWorld.data()));
    glUniform1i(glGetUniformLocation(program, "hyperbolic"), hyperbolic ? 1 : 0);
    glUniform1f(glGetUniformLocation(program, "unitsPerRadius"),
                hyperbolic ? static_cast<float>(1.0 / radiiPerUnit()) : 1.0f);
    glUniform3fv(glGetUniformLocation(program, "sunDirection"), 1, glm::value_ptr(light));
    return program;
}

void Nature::makeTreeLight(Geometry geometry)
{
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
    GLuint emptyVertexArray = 0;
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
    glGenVertexArrays(1, &emptyVertexArray);
    glBindVertexArray(emptyVertexArray);
    glDisable(GL_DEPTH_TEST);

    const GLuint program = loadLightProgram("tree_light.frag", geometry);
    glUniform1i(glGetUniformLocation(program, "rowLength"), rowLength);
    for (std::size_t i = 0; i < placed.size(); ++i)
    {
        const Model& model = models[static_cast<std::size_t>(placed[i].model)];
        const glm::mat4 place(treeModels(geometry)[i]);
        glUniform1i(glGetUniformLocation(program, "tree"), static_cast<GLint>(i));
        glUniform1i(glGetUniformLocation(program, "firstCorner"), model.firstVertex);
        glUniform1i(glGetUniformLocation(program, "firstRow"), firstRows[i]);
        glUniformMatrix4fv(glGetUniformLocation(program, "model"), 1, GL_FALSE, glm::value_ptr(place));
        glViewport(0, firstRows[i], rowLength, (model.vertexCount + rowLength - 1) / rowLength);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFinish();  // many short jobs, so that the desktop does not freeze
    }

    // Turn the picture into a plain list that shaders can look things up in.
    Sunlight& light = geometry == Geometry::Flat ? flatLight : hyperbolicLight;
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
    glDeleteVertexArrays(1, &emptyVertexArray);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(1, &picture);
}

void Nature::makeShadow(Geometry geometry)
{
    GLuint& shadow = (geometry == Geometry::Flat ? flatLight : hyperbolicLight).shadow;
    glGenTextures(1, &shadow);

    const int size = 2048;
    const int passes = look == Look::Lab ? 40 : 16;  // big lamps make softer shadows

    glBindTexture(GL_TEXTURE_2D, shadow);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, size, size, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

    GLuint framebuffer = 0;
    GLuint emptyVertexArray = 0;
    glGenFramebuffers(1, &framebuffer);
    glGenVertexArrays(1, &emptyVertexArray);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shadow, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("cannot draw the shadows of the trees");
    }

    const GLuint program = loadLightProgram("shadow.frag", geometry);
    glUniform1f(glGetUniformLocation(program, "share"), 1.0f / static_cast<float>(passes));
    glBindVertexArray(emptyVertexArray);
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
        glUniform1f(glGetUniformLocation(program, "turn"), 2.39996f * static_cast<float>(i));
        glUniform1f(glGetUniformLocation(program, "radius"), std::sqrt(part));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFinish();  // many short jobs, so that a slow card does not freeze the desktop
    }
    glDisable(GL_BLEND);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteProgram(program);
    glDeleteVertexArrays(1, &emptyVertexArray);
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

void Nature::use(GLuint program, Geometry geometry) const
{
    const Sunlight& light = sunlightIn(geometry);
    const struct
    {
        const char* name;
        GLenum kind;
        GLuint texture;
    } used[] = {
        {"sandRipples", GL_TEXTURE_2D, ground.textures[0]},      {"sandGrains", GL_TEXTURE_2D, ground.textures[1]},
        {"groundMap", GL_TEXTURE_2D, ground.textures[2]},        {"treeTriangles", GL_TEXTURE_BUFFER, textures[0]},
        {"treeNodes", GL_TEXTURE_BUFFER, textures[1]},  {"treeEdges", GL_TEXTURE_BUFFER, textures[2]},    {"sandShadow", GL_TEXTURE_2D, light.shadow},
        {"treeLight", GL_TEXTURE_BUFFER, light.treeLight},
    };
    glUseProgram(program);
    int unit = firstTextureUnit;
    for (const auto& entry : used)
    {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
        glBindTexture(entry.kind, entry.texture);
        glUniform1i(glGetUniformLocation(program, entry.name), unit);
        ++unit;
    }
    glActiveTexture(GL_TEXTURE0);
    glUniform1f(glGetUniformLocation(program, "shadowReach"), shadowReach);
    glUniform1f(glGetUniformLocation(program, "groundReach"), ground.reach);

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
        glow.push_back(model.mold.isEmpty() ? 0.0f : 1.0f);
    }
    const GLsizei count = static_cast<GLsizei>(placed.size());
    glUniform1i(glGetUniformLocation(program, "treeCount"), count);
    glUniform4fv(glGetUniformLocation(program, "treePlace"), count, reinterpret_cast<const float*>(place.data()));
    glUniform4fv(glGetUniformLocation(program, "treeCrown"), count, reinterpret_cast<const float*>(crown.data()));
    glUniform3fv(glGetUniformLocation(program, "treeLeafColor"), count, reinterpret_cast<const float*>(color.data()));
    glUniform2fv(glGetUniformLocation(program, "treeTurn"), count, reinterpret_cast<const float*>(turn.data()));
    glUniform3fv(glGetUniformLocation(program, "treeLow"), count, reinterpret_cast<const float*>(low.data()));
    glUniform3fv(glGetUniformLocation(program, "treeHigh"), count, reinterpret_cast<const float*>(high.data()));
    glUniform1iv(glGetUniformLocation(program, "treeRoot"), count, rootNodes.data());
    glUniform1fv(glGetUniformLocation(program, "treeGlow"), count, glow.data());
    if (!firstLights.empty())
    {
        glUniform1iv(glGetUniformLocation(program, "treeFirstLight"), count, firstLights.data());
    }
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

glm::vec3 Nature::low(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].low;
}

glm::vec3 Nature::high(std::size_t index) const
{
    return models[static_cast<std::size_t>(placed[index].model)].high;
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
