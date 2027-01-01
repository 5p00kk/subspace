#include "engine/objects/hand_mesh.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine
{

// Distance to a rod that is a.w thick at one end and b.w at the other.
static float rod(const glm::vec3& p, const glm::vec4& a, const glm::vec4& b)
{
    const glm::vec3 along(b - a);
    const float part = glm::clamp(glm::dot(p - glm::vec3(a), along) / glm::dot(along, along), 0.0f, 1.0f);
    return glm::length(p - glm::vec3(a) - part * along) - glm::mix(a.w, b.w, part);
}

// The smaller of two distances, with a rounded seam about "size" wide.
static float melt(float a, float b, float size)
{
    const float h = std::max(size - std::abs(a - b), 0.0f) / size;
    return std::min(a, b) - 0.25f * h * h * size;
}

// The formula is the one in hand_shape.glsl, which pulls every vertex back onto it when the hand has moved.
MeshData makeSkin(const Arm& arm)
{
    const glm::vec4 inSleeve = glm::mix(arm.wrist, arm.elbow, sleeveStart + 0.09f);
    const auto fingerPart = [&arm](const glm::vec3& p, int finger, int part)
    {
        const glm::vec4* joints = arm.joints + finger * jointCount;
        return rod(p, joints[part], joints[part + 1]);
    };
    const Shape shape = [&](const glm::vec3& p)
    {
        float palm = 1e9f;
        float fingers = 1e9f;
        for (int i = 0; i < fingerCount; ++i)
        {
            palm = melt(palm, fingerPart(p, i, 0), 0.012f);
            const float finger = melt(melt(fingerPart(p, i, 1), fingerPart(p, i, 2), 0.004f),
                                      fingerPart(p, i, 3), 0.004f);
            fingers = std::min(fingers, finger);
        }
        return melt(melt(palm, fingers, 0.009f), rod(p, arm.wrist, inSleeve), 0.018f);
    };

    glm::vec3 low = glm::min(glm::vec3(arm.wrist), glm::vec3(inSleeve)) - 0.035f;
    glm::vec3 high = glm::max(glm::vec3(arm.wrist), glm::vec3(inSleeve)) + 0.035f;
    for (const glm::vec4& joint : arm.joints)
    {
        low = glm::min(low, glm::vec3(joint) - 0.02f);
        high = glm::max(high, glm::vec3(joint) + 0.02f);
    }
    MeshData mesh = meshFromShape(shape, low, high, 0.003f);

    for (MeshVertex& vertex : mesh.vertices)
    {
        const glm::vec3& p = vertex.position;
        int owner = 0;
        float closest = 1e9f;
        for (int i = 0; i < fingerCount; ++i)
        {
            const float d = std::min({fingerPart(p, i, 1), fingerPart(p, i, 2), fingerPart(p, i, 3)});
            if (d < closest)
            {
                closest = d;
                owner = i;
            }
        }
        vertex.u = static_cast<float>(owner);

        // How far each bone it could follow is. The thumb starts moving at the wrist, but
        // its first two parts are one bone.
        const bool thumb = owner == fingerCount - 1;
        float palm = 1e9f;
        for (int i = 0; i < fingerCount - 1; ++i)
        {
            palm = std::min(palm, fingerPart(p, i, 0));
        }
        const int own = firstFingerBone + owner * bonesPerFinger;
        const std::pair<int, float> all[] = {
            {0, rod(p, arm.wrist, inSleeve)},
            {1, palm},
            {own, thumb ? std::min(fingerPart(p, owner, 0), fingerPart(p, owner, 1)) : fingerPart(p, owner, 1)},
            {own + 1, fingerPart(p, owner, 2)},
            {own + 2, fingerPart(p, owner, 3)},
        };
        float nearest = 1e9f;
        for (const auto& [bone, distance] : all)
        {
            nearest = std::min(nearest, distance);
        }

        // Near a joint two bones are about equally close, and share the vertex.
        std::vector<std::pair<float, int>> shares;
        for (const auto& [bone, distance] : all)
        {
            shares.emplace_back(std::exp(-(distance - nearest) / (bone < 2 ? 0.005f : 0.003f)), bone);
        }
        std::sort(shares.rbegin(), shares.rend());
        float sum = 0.0f;
        for (std::size_t i = 0; i < 4; ++i)
        {
            sum += shares[i].first;
        }
        BoneWeights weights;
        for (std::size_t i = 0; i < 4; ++i)
        {
            weights.bones[i] = static_cast<std::uint8_t>(shares[i].second);
            weights.weights[i] = shares[i].first / sum;
        }
        mesh.bones.push_back(weights);
    }
    return mesh;
}

// A tube of cloth with folds, laid out in rings.
static MeshData makeTube(const Arm& arm, bool suit)
{
    const glm::vec3 wrist(arm.wrist);
    const float size = glm::length(glm::vec3(arm.elbow) - wrist);
    const glm::vec3 along = (glm::vec3(arm.elbow) - wrist) / size;
    const glm::vec3 side = glm::normalize(glm::cross(along, arm.back));
    const glm::vec3 top = glm::cross(side, along);
    const float start = suit ? suitStart : sleeveStart;
    const auto radiusAt = [size, suit, start](float place, float angle)
    {
        const float way = place / size;
        if (suit)
        {
            // Must match suitRadius() in hand_shape.glsl.
            const float x = place - start * size;
            const float ring = 0.0405f - 0.0016f * std::exp(-std::pow((x - 0.011f) / 0.0016f, 2.0f));
            const float rolls = std::sqrt(std::abs(std::sin(x * 130.0f + 0.25f * std::sin(angle + 1.0f))) + 0.02f);
            const float soft = 0.0385f + 0.060f * std::max(x - 0.022f, 0.0f) + 0.0042f * rolls +
                               0.0008f * std::sin(3.0f * angle + 60.0f * x);
            return glm::mix(ring, soft, glm::smoothstep(0.0215f, 0.0245f, x));
        }
        const float folds = std::sin(place * 190.0f + 1.6f * std::sin(angle + 1.0f) + 0.8f * std::sin(3.0f * angle));
        return glm::mix(0.034f, 0.055f, glm::clamp((way - sleeveStart) / (1.0f - sleeveStart), 0.0f, 1.0f)) +
               0.0016f * folds + 0.0012f * std::sin(2.0f * angle + way * 14.0f);
    };

    // The rings go from inside the cuff, around its edge, and up to behind the elbow.
    struct Ring
    {
        float place;     // from the wrist
        float outwards;  // from the middle of the cloth
        float turned;    // where the cloth faces: 1 out, -1 in, 0 towards the hand
    };
    const float thickness = 0.0027f;
    const float cuff = start * size;
    std::vector<Ring> rings;
    for (int i = 3; i > 0; --i)
    {
        rings.push_back({cuff + 0.010f * static_cast<float>(i), -thickness, -1.0f});
    }
    for (int i = 0; i <= 6; ++i)
    {
        const float turned = std::sin(glm::half_pi<float>() * (static_cast<float>(i) / 3.0f - 1.0f));
        rings.push_back({cuff - thickness * std::sqrt(std::max(1.0f - turned * turned, 0.0f)), thickness * turned, turned});
    }
    for (float place = cuff + 0.004f; place < 1.2f * size; place += suit ? 0.002f : 0.004f)
    {
        rings.push_back({place, thickness, 1.0f});
    }

    MeshData mesh;
    const std::uint32_t around = 48;
    for (const Ring& ring : rings)
    {
        for (std::uint32_t i = 0; i <= around; ++i)
        {
            const float angle = glm::two_pi<float>() * (static_cast<float>(i) / static_cast<float>(around) - 0.5f);
            const glm::vec3 out = std::sin(angle) * side + std::cos(angle) * top;
            const glm::vec3 onwards = std::cos(angle) * side - std::sin(angle) * top;
            const float radius = radiusAt(ring.place, angle);
            const float e = 0.001f;
            const float slopeAlong = (radiusAt(ring.place + e, angle) - radiusAt(ring.place - e, angle)) / (2.0f * e);
            const float slopeAround = (radiusAt(ring.place, angle + e) - radiusAt(ring.place, angle - e)) / (2.0f * e);
            const glm::vec3 cloth = glm::normalize(out - slopeAlong * along - slopeAround / radius * onwards);
            const float edge = std::sqrt(std::max(1.0f - ring.turned * ring.turned, 0.0f));
            mesh.vertices.push_back({wrist + ring.place * along + (radius + ring.outwards) * out, ring.place - cuff,
                                     glm::normalize(ring.turned * cloth - edge * along), angle});
            mesh.bones.push_back({{0, 0, 0, 0}, {1.0f, 0.0f, 0.0f, 0.0f}});
        }
    }
    const std::uint32_t row = around + 1;
    for (std::uint32_t ring = 0; ring + 1 < rings.size(); ++ring)
    {
        for (std::uint32_t i = 0; i < around; ++i)
        {
            const std::uint32_t a = ring * row + i;
            mesh.triangles.insert(mesh.triangles.end(), {a, a + row + 1, a + row, a, a + 1, a + row + 1});
        }
    }
    return mesh;
}

MeshData makeSleeve(const Arm& arm)
{
    return makeTube(arm, false);
}

MeshData makeSuitSleeve(const Arm& arm)
{
    return makeTube(arm, true);
}

} // namespace engine
