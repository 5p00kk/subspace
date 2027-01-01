#include "engine/objects/hand_things.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/objects/nature.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <iterator>
#include <type_traits>
#include <vector>

namespace engine
{

// Kinds of surface, kept in u. Must match hand_things.frag.
static const float paper = 0.0f;
static const float gold = 1.0f;
static const float stone = 2.0f;
static const float ash = 3.0f;

static const float filterEnd = -0.026f;  // metres along the cigarette, from where the fingers hold it
static const float burningEnd = 0.034f;

// A surface that goes around the y axis, through points that are (radius, height). An oval if
// "wide" is not 1.
static void addTurned(MeshData& mesh, const std::vector<glm::vec2>& outline, float kind, float wide = 1.0f)
{
    const int sides = 28;
    for (std::size_t i = 0; i + 1 < outline.size(); ++i)
    {
        const glm::vec2 a = outline[i];
        const glm::vec2 b = outline[i + 1];
        const glm::vec2 out = glm::normalize(glm::vec2(b.y - a.y, a.x - b.x));
        const auto corner = [&](const glm::vec2& p, int side)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(side) / static_cast<float>(sides);
            const glm::vec3 way(std::cos(angle), 0.0f, std::sin(angle));
            mesh.vertices.push_back({glm::vec3(wide * p.x * way.x, p.y, p.x * way.z), p.y,
                                     glm::normalize(glm::vec3(out.x * way.x / wide, out.y, out.x * way.z)), kind});
        };
        for (int side = 0; side < sides; ++side)
        {
            corner(a, side);
            corner(b, side);
            corner(b, side + 1);
            corner(a, side);
            corner(b, side + 1);
            corner(a, side + 1);
        }
    }
}

static MeshData makeCigarette()
{
    MeshData mesh;
    const float radius = 0.0039f;
    addTurned(mesh, {{0.0f, filterEnd}, {radius, filterEnd}, {radius, burningEnd - 0.009f}, {0.93f * radius, burningEnd - 0.004f},
                     {0.70f * radius, burningEnd - 0.001f}, {0.0f, burningEnd}}, paper);
    return mesh;
}

// Around a finger that points along z, with the stone on its back, which is up.
static MeshData makeRing()
{
    MeshData mesh;
    const float inner = 0.0101f;
    const int around = 40;
    const int across = 10;
    const auto corner = [&](int i, int k)
    {
        // The band gets wider and thicker towards the stone.
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / around;
        const float turn = glm::two_pi<float>() * static_cast<float>(k) / across;
        const float near = std::pow(0.5f + 0.5f * std::cos(angle), 3.0f);
        const float thick = 0.0008f + 0.0006f * near;
        const float wide = 0.0021f + 0.0026f * near;
        const glm::vec3 out(std::sin(angle), std::cos(angle), 0.0f);
        const glm::vec3 place = (inner + thick * (1.0f + std::cos(turn))) * out + glm::vec3(0.0f, 0.0f, wide * std::sin(turn));
        const glm::vec3 normal = glm::normalize(std::cos(turn) / thick * out + glm::vec3(0.0f, 0.0f, std::sin(turn) / wide));
        mesh.vertices.push_back({place, 0.0f, normal, gold});
    };
    for (int i = 0; i < around; ++i)
    {
        for (int k = 0; k < across; ++k)
        {
            corner(i, k);
            corner(i + 1, k);
            corner(i + 1, k + 1);
            corner(i, k);
            corner(i + 1, k + 1);
            corner(i, k + 1);
        }
    }

    // A rim of gold, and a flat stone in it.
    const float low = inner + 0.0004f;
    addTurned(mesh, {{0.0062f, low}, {0.0078f, low + 0.0015f}, {0.0078f, low + 0.0029f}, {0.0074f, low + 0.0033f}, {0.0068f, low + 0.0030f}}, gold, 0.88f);
    addTurned(mesh, {{0.0069f, low + 0.0029f}, {0.0060f, low + 0.0034f}, {0.0f, low + 0.0036f}}, stone, 0.88f);
    return mesh;
}

static MeshData makeCrumb()
{
    MeshData mesh;
    addTurned(mesh, {{0.0f, -0.8f}, {0.8f, -0.4f}, {1.0f, 0.2f}, {0.5f, 0.7f}, {0.0f, 0.8f}}, ash, 0.7f);
    return mesh;
}

HandThings::HandThings()
    : programs({"hand_things.vert"}, natureShader({"hand_things.frag"}))
{
}

HandThings::~HandThings()
{
    destroyMesh(cigarette);
    destroyMesh(ring);
    destroyMesh(crumb);
}

bool HandThings::hasCigarette(Look look)
{
    return look == Look::Jungle;
}

void HandThings::drawAsh(GLuint program, const glm::vec3& tip, double time, float sinceAsh)
{
    static_assert(std::size(ashTaps) == std::extent_v<decltype(falls)>);
    for (std::size_t i = 0; i < std::size(falls); ++i)
    {
        Fall& fall = falls[i];
        if (lastAsh < ashTaps[i] && sinceAsh >= ashTaps[i])
        {
            fall = {tip, time};
        }
        const float seconds = static_cast<float>(time - fall.time);
        if (seconds > 0.8f)
        {
            continue;
        }
        const int crumbs = 9;
        for (int k = 0; k < crumbs; ++k)
        {
            // Flakes are light: they soon stop getting faster.
            const float own = std::fmod(0.618f * static_cast<float>(k + 1) + 0.37f * static_cast<float>(i), 1.0f);
            const float angle = 2.4f * static_cast<float>(k);
            const float drop = 0.8f * (seconds - 0.12f * (1.0f - std::exp(-seconds / 0.12f))) * (0.7f + 0.6f * own);
            const glm::vec3 aside = (0.003f + 0.05f * own * seconds) * glm::vec3(std::cos(angle), 0.0f, std::sin(angle));
            glm::mat4 place = glm::translate(glm::mat4(1.0f), fall.start + aside - glm::vec3(0.0f, drop, 0.0f));
            place = glm::rotate(place, angle + 9.0f * own * seconds, glm::normalize(glm::vec3(own, 1.0f, 0.4f)));
            setUniform(program, "place", glm::scale(place, glm::vec3(0.0011f + 0.0016f * own)));
            crumb.draw();
        }
    }
    lastAsh = sinceAsh;
}

void HandThings::draw(Look look, const Arm& left, const Arm& right, double time, float sinceAsh, const std::function<void(GLuint)>& prepare)
{
    if (!hasCigarette(look))
    {
        return;
    }
    if (cigarette.vertexArray == 0)
    {
        cigarette = uploadMesh(makeCigarette());
        ring = uploadMesh(makeRing());
        crumb = uploadMesh(makeCrumb());
    }

    // Between the index and the middle finger. It stays with the index finger when we snap.
    const glm::mat4& index = right.bones[firstFingerBone + 1];
    const glm::vec3 along = glm::normalize(glm::vec3(-0.10f, 0.92f, 0.38f));
    const glm::vec3 side = glm::normalize(glm::cross(along, glm::vec3(0.0f, 0.0f, 1.0f)));
    const glm::mat4 inFingers = index * glm::mat4(glm::vec4(side, 0.0f), glm::vec4(along, 0.0f), glm::vec4(glm::cross(side, along), 0.0f),
                                                  glm::vec4(-0.0128f, 0.0f, 0.010f, 1.0f));

    // Halfway to the first joint of the index finger, which we see best.
    const glm::mat4 onFinger = left.bones[firstFingerBone] *
                               glm::mat4(glm::vec4(1.0f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f), glm::vec4(0.0f, 0.0f, 1.0f, 0.0f),
                                         glm::vec4(0.0f, 0.0f, 0.021f, 1.0f));

    const GLuint program = programs.use(look);
    prepare(program);
    setUniform(program, "burningEnd", burningEnd);
    setUniform(program, "place", inFingers);
    cigarette.draw();
    setUniform(program, "place", onFinger);
    ring.draw();
    drawAsh(program, glm::vec3(inFingers * glm::vec4(0.0f, burningEnd, 0.0f, 1.0f)), time, sinceAsh);
}

} // namespace engine
