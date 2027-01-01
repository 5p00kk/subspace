#include "engine/objects/leaf_camera.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/objects/leaf.hpp"
#include "engine/objects/mold_hands.hpp"
#include "engine/objects/nature.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace engine
{

// Kinds of surface, kept in u. Must match leaf_camera.frag. Leaves have u from 0 to 1.
static const float twig = 10.0f;
static const float moss = 11.0f;
static const float black = 12.0f;
static const float glass = 13.0f;
static const float berry = 14.0f;
static const float brightLine = 15.0f;

// All in metres. The origin is the middle of the hole we look into, and z points at us.
static const float eyeDistance = 0.027f;
static const glm::vec2 holeHalf(0.0188f, 0.0125f);
static const glm::vec3 finderHalf(0.0345f, 0.0240f, 0.0070f);
static const glm::vec3 bodyHalf(0.0750f, 0.0420f, 0.0275f);
static const float finderFoot = 0.022f;  // how high the finder stands, or we would see the body through it
static const glm::vec3 bodyMiddle(0.0f, -finderHalf.y - finderFoot - bodyHalf.y, -bodyHalf.z);

static void addQuad(MeshData& mesh, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, float kind)
{
    const glm::vec3 normal = glm::normalize(glm::cross(b - a, d - a));
    for (const glm::vec3& corner : {a, b, c, a, c, d})
    {
        mesh.vertices.push_back({corner, 0.0f, normal, kind});
    }
}

static void addBox(MeshData& mesh, const glm::vec3& middle, const glm::vec3& half, float kind)
{
    for (int axis = 0; axis < 3; ++axis)
    {
        for (const float side : {-1.0f, 1.0f})
        {
            glm::vec3 out(0.0f);
            glm::vec3 u(0.0f);
            glm::vec3 v(0.0f);
            out[axis] = side * half[axis];
            u[(axis + 1) % 3] = side * half[(axis + 1) % 3];
            v[(axis + 2) % 3] = half[(axis + 2) % 3];
            addQuad(mesh, middle + out - u - v, middle + out + u - v, middle + out + u + v, middle + out - u + v, kind);
        }
    }
}

// A surface around an axis, through points that are (radius, way along it).
static void addTurned(MeshData& mesh, const glm::vec3& start, const glm::vec3& axis, const std::vector<glm::vec2>& outline, float kind)
{
    const int sides = 18;
    const glm::vec3 x = glm::normalize(glm::cross(axis, std::abs(axis.y) > 0.7f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f)));
    const glm::vec3 y = glm::cross(axis, x);
    for (std::size_t i = 0; i + 1 < outline.size(); ++i)
    {
        const glm::vec2 a = outline[i];
        const glm::vec2 b = outline[i + 1];
        const glm::vec2 out = glm::normalize(glm::vec2(b.y - a.y, a.x - b.x));
        const auto corner = [&](const glm::vec2& p, int side)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(side) / static_cast<float>(sides);
            const glm::vec3 way = std::cos(angle) * x + std::sin(angle) * y;
            mesh.vertices.push_back({start + p.x * way + p.y * axis, angle, out.x * way + out.y * axis, kind});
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

// Lays leaves onto things, each a little differently.
class LeafLayer
{
public:
    // Without "any" it lays none.
    LeafLayer(MeshData& target, bool any)
        : mesh(target),
          isOn(any)
    {
    }

    void add(const glm::vec3& stem, const glm::vec3& direction, const glm::vec3& out, float length)
    {
        if (!isOn)
        {
            return;
        }
        const glm::vec3 side = glm::cross(direction, out);
        const glm::vec3 way = glm::normalize(direction + between(-0.45f, 0.45f) * side + between(0.02f, 0.16f) * out);
        const glm::vec3 across = glm::normalize(glm::cross(way, out));
        const float size = length * between(0.8f, 1.25f);
        addLeaf(mesh, {stem + between(0.0003f, 0.0016f) * out, way, across, size, 0.30f * size, static_cast<int>(between(0.0f, 15.9f))}, stem - out);
    }

    // Like tiles on a roof, which hang down along -v.
    void cover(const glm::vec3& middle, const glm::vec3& u, const glm::vec3& v, float length)
    {
        const glm::vec3 out = glm::normalize(glm::cross(u, v));
        const int columns = static_cast<int>(std::ceil(2.0f * glm::length(u) / (0.42f * length)));
        const int rows = static_cast<int>(std::ceil(2.0f * glm::length(v) / (0.48f * length)));
        for (int row = 0; row < rows; ++row)
        {
            for (int column = 0; column < columns; ++column)
            {
                const float a = (static_cast<float>(column) + between(0.1f, 0.9f)) / static_cast<float>(columns);
                const float b = (static_cast<float>(row) + between(0.2f, 0.8f)) / static_cast<float>(rows);
                add(middle + (2.0f * a - 1.0f) * u + (1.0f - 1.7f * b) * v, -glm::normalize(v), out, length);
            }
        }
    }

    float between(float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    }

private:
    MeshData& mesh;
    bool isOn;
    std::mt19937 random{4};
};

static MeshData makeBody(bool withLeaves)
{
    MeshData mesh;
    LeafLayer leaves(mesh, withLeaves);
    const glm::vec3 x(1.0f, 0.0f, 0.0f);
    const glm::vec3 y(0.0f, 1.0f, 0.0f);
    const glm::vec3 z(0.0f, 0.0f, 1.0f);

    // The box, with twigs along its edges.
    addBox(mesh, bodyMiddle, bodyHalf, moss);
    const float size = 0.017f;
    leaves.cover(bodyMiddle + bodyHalf.z * z, bodyHalf.x * x, bodyHalf.y * y, size);
    leaves.cover(bodyMiddle - bodyHalf.z * z, -bodyHalf.x * x, bodyHalf.y * y, size);
    leaves.cover(bodyMiddle + bodyHalf.x * x, -bodyHalf.z * z, bodyHalf.y * y, size);
    leaves.cover(bodyMiddle - bodyHalf.x * x, bodyHalf.z * z, bodyHalf.y * y, size);
    leaves.cover(bodyMiddle + bodyHalf.y * y, bodyHalf.x * x, -bodyHalf.z * z, size);
    for (int axis = 0; axis < 3; ++axis)
    {
        for (const float a : {-1.0f, 1.0f})
        {
            for (const float b : {-1.0f, 1.0f})
            {
                glm::vec3 along(0.0f);
                along[axis] = 1.0f;
                glm::vec3 start = bodyMiddle - bodyHalf[axis] * along;
                start[(axis + 1) % 3] += a * bodyHalf[(axis + 1) % 3];
                start[(axis + 2) % 3] += b * bodyHalf[(axis + 2) % 3];
                const float length = 2.0f * bodyHalf[axis];
                addTurned(mesh, start, along, {{0.0f, -0.004f}, {0.0022f, -0.003f}, {0.0027f, 0.3f * length}, {0.0021f, 0.7f * length},
                                               {0.0025f, length + 0.003f}, {0.0f, length + 0.004f}}, twig);
            }
        }
    }

    // The lens looks away from us.
    const glm::vec3 front = bodyMiddle - bodyHalf.z * z;
    addTurned(mesh, front, -z, {{0.026f, 0.0f}, {0.025f, 0.012f}, {0.021f, 0.013f}, {0.020f, 0.032f}, {0.016f, 0.033f}, {0.015f, 0.026f}}, twig);
    addTurned(mesh, front, -z, {{0.0155f, 0.026f}, {0.010f, 0.029f}, {0.0f, 0.030f}}, glass);
    for (int i = 0; i < 26; ++i)
    {
        const float angle = 2.4f * static_cast<float>(i);
        const glm::vec3 out = std::cos(angle) * x + std::sin(angle) * y;
        leaves.add(front + 0.0215f * out - leaves.between(0.002f, 0.020f) * z, -z, out, 0.014f);
    }

    // Two knobs to wind the film, and a berry to press.
    const glm::vec3 top = bodyMiddle + bodyHalf.y * y;
    for (const float side : {-0.058f, 0.050f})
    {
        addTurned(mesh, top + side * x, y, {{0.0095f, 0.0f}, {0.0100f, 0.006f}, {0.0085f, 0.009f}, {0.0f, 0.0095f}}, twig);
    }
    addTurned(mesh, top + 0.066f * x + 0.012f * z, y, {{0.0030f, 0.0f}, {0.0048f, 0.003f}, {0.0050f, 0.005f}, {0.0040f, 0.008f}, {0.0f, 0.0095f}}, berry);

    // The viewfinder: a frame of moss with leaves around the hole, which gets wider with
    // distance so that its far end stays out of the way.
    const float depth = 2.0f * finderHalf.z;
    const glm::vec2 farHalf = 1.02f * holeHalf * (eyeDistance + depth) / eyeDistance;
    for (const float side : {-1.0f, 1.0f})
    {
        const float wide = 0.5f * (finderHalf.x - farHalf.x);
        const float high = 0.5f * (finderHalf.y - farHalf.y);
        addBox(mesh, {side * (finderHalf.x - wide), 0.0f, -finderHalf.z}, {wide, finderHalf.y, finderHalf.z}, moss);
        addBox(mesh, {0.0f, side * (finderHalf.y - high), -finderHalf.z}, {finderHalf.x, high, finderHalf.z}, moss);
        leaves.cover({side * finderHalf.x, 0.0f, -finderHalf.z}, -side * finderHalf.z * z, finderHalf.y * y, 0.011f);
    }
    const glm::vec3 foot(0.0f, -finderHalf.y - 0.5f * finderFoot, -finderHalf.z);
    addBox(mesh, foot, {0.8f * finderHalf.x, 0.5f * finderFoot, finderHalf.z}, moss);
    leaves.cover(foot + finderHalf.z * z, 0.8f * finderHalf.x * x, 0.5f * finderFoot * y, 0.013f);
    leaves.cover({0.0f, finderHalf.y, -finderHalf.z}, finderHalf.x * x, -finderHalf.z * z, 0.011f);
    const glm::vec2 turns[] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    for (int i = 0; i < 4; ++i)
    {
        const glm::vec2 a = turns[i];
        const glm::vec2 b = turns[(i + 1) % 4];
        const glm::vec3 nearA(a * holeHalf, 0.0f);
        const glm::vec3 nearB(b * holeHalf, 0.0f);
        const glm::vec3 edgeA(a * glm::vec2(finderHalf), 0.0f);
        const glm::vec3 edgeB(b * glm::vec2(finderHalf), 0.0f);
        addQuad(mesh, nearA, nearB, glm::vec3(b * farHalf, -depth), glm::vec3(a * farHalf, -depth), black);
        addQuad(mesh, edgeA, edgeB, nearB, nearA, moss);

        const glm::vec3 out = glm::normalize(glm::vec3(0.5f * (a + b), 0.0f));
        const int count = i % 2 == 0 ? 34 : 24;
        for (int layer = 0; layer < 2; ++layer)
        {
            for (int k = 0; k < count; ++k)
            {
                // A little beyond the ends as well, for the corners.
                const float part = 1.5f * (static_cast<float>(k) + leaves.between(0.1f, 0.9f)) / static_cast<float>(count) - 0.25f;
                const float away = layer == 0 ? 0.0055f : -0.0004f;
                leaves.add(glm::mix(nearA, nearB, part) + away * out, out, z, 0.0095f);
                leaves.add(glm::mix(glm::vec3(a * farHalf, -depth), glm::vec3(b * farHalf, -depth), part) + 0.0015f * out, out, -z, 0.0080f);
            }
        }

        // A bright corner, which shows what will be on the photo.
        const glm::vec2 corner = 0.88f * a * farHalf;
        const float thick = 0.00022f;
        const float length = 0.0045f;
        const float away = -depth + 0.0005f;
        const glm::vec2 inwards = -a * length;
        addQuad(mesh, {corner.x, corner.y - thick, away}, {corner.x + inwards.x, corner.y - thick, away}, {corner.x + inwards.x, corner.y + thick, away}, {corner.x, corner.y + thick, away}, brightLine);
        addQuad(mesh, {corner.x - thick, corner.y, away}, {corner.x + thick, corner.y, away}, {corner.x + thick, corner.y + inwards.y, away}, {corner.x - thick, corner.y + inwards.y, away}, brightLine);
    }
    return mesh;
}

static MeshData makeShutter()
{
    MeshData mesh;
    const glm::vec2 half = 1.4f * holeHalf;
    const float away = -finderHalf.z;
    addQuad(mesh, {-half.x, -half.y, away}, {half.x, -half.y, away}, {half.x, half.y, away}, {-half.x, half.y, away}, black);
    return mesh;
}

static Mold makeMold()
{
    std::mt19937 random(9);
    const auto between = [&random](float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    };
    std::vector<StemPath> stems;
    const auto addStem = [&stems](std::vector<glm::vec3> corners, float radius)
    {
        for (glm::vec3& corner : corners)
        {
            corner *= moldHandScale;
        }
        stems.push_back(stemAlong(std::move(corners), moldHandScale * radius, 300 + static_cast<int>(stems.size())));
    };

    // Around the front and the back of the box, and across from one to the other.
    const auto onBox = [](float x, float y, float z)
    {
        return bodyMiddle + glm::vec3(x, y, z) * bodyHalf;
    };
    for (const float z : {1.03f, -1.03f})
    {
        addStem({onBox(0.0f, -1.0f, z), onBox(-1.05f, -1.05f, z), onBox(-1.05f, 1.05f, z), onBox(0.0f, 1.0f, z)}, 0.0042f);
        addStem({onBox(0.0f, 1.0f, z), onBox(1.05f, 1.05f, z), onBox(1.05f, -1.05f, z), onBox(0.0f, -1.0f, z)}, 0.0042f);
        addStem({onBox(-0.95f, -0.8f, z), onBox(-0.3f, 0.6f, z), onBox(0.4f, -0.7f, z), onBox(0.95f, 0.7f, z)}, 0.0036f);
        addStem({onBox(-0.95f, 0.5f, z), onBox(-0.2f, -0.8f, z), onBox(0.3f, 0.8f, z), onBox(0.95f, -0.5f, z)}, 0.0036f);
    }
    for (const float x : {-1.0f, -0.55f, 0.55f, 1.0f})
    {
        addStem({onBox(x, 1.03f, 1.0f), onBox(0.9f * x, 1.10f, 0.0f), onBox(x, 1.03f, -1.0f)}, 0.0036f);
    }

    // Up both sides of the finder and over its top, well away from the hole.
    const float away = 0.004f;
    for (const float side : {-1.0f, 1.0f})
    {
        const float x = side * (finderHalf.x - away);
        const float y = finderHalf.y - away;
        const float foot = -finderHalf.y - finderFoot;
        addStem({{0.6f * x, foot, 0.0f}, {x, -y, 0.0f}, {x, y, 0.0f}, {0.0f, y + 0.001f, 0.0f}}, 0.0040f);
        addStem({{0.0f, -y - 0.002f, 0.0f}, {0.6f * x, -y - 0.001f, 0.0f}, {1.05f * x, 0.0f, -finderHalf.z}, {x, y, -finderHalf.z}}, 0.0034f);
        addStem({{0.3f * x, foot, 0.0f}, {0.2f * x, 0.5f * foot - 0.5f * y, 0.0f}, {-0.5f * x, -y - 0.002f, 0.0f}}, 0.0036f);
    }
    std::vector<glm::vec3> ring;
    for (int i = 0; i <= 10; ++i)
    {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / 10.0f;
        ring.push_back(bodyMiddle + glm::vec3(0.022f * std::cos(angle), 0.022f * std::sin(angle), -bodyHalf.z - 0.031f));
    }
    addStem(ring, 0.0034f);

    Mold mold;
    weaveMold(stems, 0.45f, mold);

    // Berries sit on the box, in the corners of the finder, and one is there to press.
    const auto addBerry = [&](const glm::vec3& place, float radius)
    {
        mold.berries.push_back({moldHandScale * place, moldHandScale * radius, between(0.0f, 1.0f)});
    };
    for (int i = 0; i < 46; ++i)
    {
        const float x = between(-1.0f, 1.0f);
        const float other = between(-1.0f, 1.0f);
        addBerry(i % 3 == 0 ? onBox(x, 1.05f, other) : onBox(x, other, i % 3 == 1 ? 1.05f : -1.05f), between(0.0016f, 0.0042f));
    }
    for (int i = 0; i < 18; ++i)
    {
        const float side = i % 2 == 0 ? -1.0f : 1.0f;
        addBerry({side * (finderHalf.x - between(0.000f, 0.006f)), (i % 4 < 2 ? 1.0f : -1.0f) * (finderHalf.y - between(0.000f, 0.010f)), between(-0.012f, 0.0f)}, between(0.0012f, 0.0030f));
    }
    addBerry(onBox(0.88f, 1.0f, 0.44f) + glm::vec3(0.0f, 0.004f, 0.0f), 0.0060f);
    return mold;
}

LeafCamera::LeafCamera()
    : programs({"leaf_camera.vert"}, natureShader({"leaf_camera.frag"}))
{
}

LeafCamera::~LeafCamera()
{
    destroyMesh(body);
    destroyMesh(bareBody);
    destroyMesh(shutter);
}

glm::mat4 LeafCamera::placeAt(float raised)
{
    // Up from below, where we can look at it, and then to the eye. That gets closer by equal
    // factors in equal times, or it would seem to jump at the end.
    const float rise = glm::smoothstep(0.20f, 0.60f, raised);
    const float close = glm::smoothstep(0.58f, 1.0f, raised);
    const float holdDistance = 0.28f;
    const float distance = holdDistance * std::pow(eyeDistance / holdDistance, close);
    const float aside = (1.0f - close) * distance / holdDistance;
    const glm::vec3 position(0.01f * aside, glm::mix(-0.38f, 0.015f, rise) * aside, -distance);
    glm::mat4 place = glm::translate(glm::mat4(1.0f), position);
    place = glm::rotate(place, glm::mix(0.9f, 0.45f, rise) * (1.0f - close), glm::vec3(1.0f, 0.0f, 0.0f));
    return glm::rotate(place, glm::mix(0.9f, 0.35f, rise) * (1.0f - close), glm::vec3(0.0f, 1.0f, 0.0f));
}

ArmPose LeafCamera::gripAt(const glm::mat4& place, bool left)
{
    // Every pose is one of the right arm, so for the left one the camera is mirrored.
    const glm::mat4 mirror = glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f));
    const glm::mat4 own = left ? mirror * place * mirror : place;
    const auto turned = [&own](const glm::vec3& way)
    {
        return glm::vec3(own * glm::vec4(way, 0.0f));
    };
    ArmPose pose;
    pose.wrist = glm::vec3(own * glm::vec4(bodyHalf.x + 0.024f, bodyMiddle.y - 0.032f, 0.060f, 1.0f));
    pose.elbow = pose.wrist + 0.39f * glm::normalize(glm::vec3(0.42f, -0.62f, 0.60f));
    pose.pointing = turned({-0.04f, 0.22f, -1.0f});
    pose.back = turned({1.0f, 0.10f, 0.0f});
    pose.curl = 0.72f;
    pose.spread = 0.1f;
    return pose;
}

const MoldMesh& LeafCamera::mold()
{
    if (moldMesh.isEmpty())
    {
        moldMesh.upload(makeMold());
    }
    return moldMesh;
}

void LeafCamera::draw(Look look, const glm::mat4& place, bool shutterClosed, const std::function<void(GLuint)>& prepare)
{
    if (body.vertexArray == 0)
    {
        body = uploadMesh(makeBody(true));
        bareBody = uploadMesh(makeBody(false));
        shutter = uploadMesh(makeShutter());
    }
    const GLuint program = programs.use(look);
    prepare(program);
    setUniform(program, "place", place);
    (look == Look::Dark ? bareBody : body).draw();
    if (shutterClosed)
    {
        shutter.draw();
    }
}

} // namespace engine
