#include "engine/objects/hands.hpp"

#include "engine/core/look.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine
{

namespace
{

// Must match hand_shape.glsl and hands.vert.
const int fingerCount = 5;  // index, middle, ring, little finger, thumb
const int jointCount = 5;   // from the wrist to the fingertip
const int boneCount = 17;   // forearm, hand, three in each finger and three in the thumb
const int firstFingerBone = 2;
const int bonesPerFinger = 3;
const float sleeveStart = 0.17f;  // part of the way from the wrist to the elbow

// One arm, in the camera's frame: +x right, +y up, -z forward. The w of each joint is
// how thick the finger is there.
struct Arm
{
    glm::vec4 joints[fingerCount * jointCount];
    glm::vec3 nails[fingerCount];  // which way each fingernail faces
    glm::vec4 wrist;
    glm::vec4 elbow;
    glm::vec3 back;  // out of the back of the hand
    glm::mat4 bones[boneCount];  // where each bone is and how it is turned
};

using Pose = Hands::Pose;

Pose blend(const Pose& a, const Pose& b, float part)
{
    return {glm::mix(a.wrist, b.wrist, part),       glm::mix(a.elbow, b.elbow, part),
            glm::mix(a.pointing, b.pointing, part), glm::mix(a.back, b.back, part),
            glm::mix(a.curl, b.curl, part),         glm::mix(a.spread, b.spread, part)};
}

// All poses are for the right hand. The left one is its mirror image.
Pose makePose(const Motion& motion, const glm::vec2& sway, double time, bool left)
{
    const Pose relaxed = {{0.175f, -0.185f, -0.37f}, {0.33f, -0.36f, -0.06f},
                          {-0.02f, 0.30f, -1.0f},    {0.22f, 1.0f, 0.30f}, 0.26f, 0.40f};
    const Pose fist = {{0.170f, -0.165f, -0.35f}, {0.31f, -0.36f, -0.08f},
                       {-0.12f, 0.50f, -1.0f},    {0.65f, 0.80f, 0.40f}, 1.20f, 0.0f};
    const Pose leap = {{0.245f, -0.120f, -0.39f}, {0.38f, -0.33f, -0.08f},
                       {0.10f, 0.50f, -1.0f},    {0.20f, 1.0f, 0.50f}, 0.13f, 1.0f};

    Pose pose = blend(relaxed, fist, motion.running * motion.walking);
    pose = blend(pose, leap, motion.airborne);

    // The arms swing against each other, one forward while the other goes back.
    const float side = left ? glm::pi<float>() : 0.0f;
    const float phase = static_cast<float>(motion.stride) + side;
    const float swing = motion.walking * glm::mix(0.030f, 0.075f, motion.running);
    const float lift = 0.45f * swing;
    pose.wrist += glm::vec3(-0.45f * swing * std::sin(phase - 0.3f),
                            lift * (std::sin(phase + 0.4f) - 0.35f * std::cos(2.0f * phase)),
                            -swing * std::sin(phase));
    pose.elbow += glm::vec3(0.0f, 0.3f * lift * std::sin(phase), -0.8f * swing * std::sin(phase));
    pose.wrist.y += 0.006f * motion.walking * std::cos(2.0f * phase);
    pose.pointing.y += 2.0f * swing * std::sin(phase - 0.6f);

    // Breathing, and never holding perfectly still.
    const float t = static_cast<float>(time) + (left ? 1.7f : 0.0f);
    pose.wrist += glm::vec3(0.0015f * std::sin(0.9f * t), 0.0035f * std::sin(1.5f * t), 0.0f);
    pose.pointing.y += 0.02f * std::sin(1.1f * t + 0.5f);
    pose.curl += 0.035f * std::sin(0.8f * t);

    // Rising pulls the hands down, falling lets them float up, and landing jolts them.
    const float drop = glm::clamp(0.006f * motion.rising, -0.035f, 0.035f) + 0.22f * motion.landing;
    pose.wrist.y -= drop;
    pose.elbow.y -= 0.6f * drop;

    const glm::vec3 lag(left ? -sway.x : sway.x, -sway.y, 0.0f);
    pose.wrist += lag;
    pose.elbow += 0.5f * lag;
    return pose;
}

// A bone that starts at "origin" and points along z.
glm::mat4 makeBone(const glm::vec3& origin, const glm::vec3& along, const glm::vec3& up)
{
    const glm::vec3 z = glm::normalize(along);
    const glm::vec3 x = glm::normalize(glm::cross(up, z));
    return glm::mat4(glm::vec4(x, 0.0f), glm::vec4(glm::cross(z, x), 0.0f), glm::vec4(z, 0.0f),
                     glm::vec4(origin, 1.0f));
}

Arm makeArm(const Pose& pose, double time, bool left)
{
    // The hand's own axes. "across" points from the thumb to the little finger.
    const glm::vec3 ahead = glm::normalize(pose.pointing);
    const glm::vec3 across = glm::normalize(glm::cross(ahead, pose.back));
    const glm::vec3 back = glm::cross(across, ahead);
    const auto place = [&](float x, float y, float z)
    {
        return pose.wrist + x * across + y * back + z * ahead;
    };

    struct Finger
    {
        glm::vec3 knuckle;  // across, back, ahead
        float lengths[3];
        float outwards;     // how it fans out when the hand is spread
        float thickness;
    };
    const Finger fingers[4] = {
        {{-0.0300f, 0.003f, 0.088f}, {0.043f, 0.026f, 0.020f}, -0.20f, 1.00f},
        {{-0.0085f, 0.007f, 0.093f}, {0.047f, 0.030f, 0.021f}, -0.04f, 1.03f},
        {{0.0130f, 0.005f, 0.088f}, {0.044f, 0.028f, 0.021f}, 0.11f, 0.97f},
        {{0.0320f, -0.001f, 0.078f}, {0.034f, 0.020f, 0.018f}, 0.28f, 0.85f},
    };

    Arm arm;
    arm.back = back;
    arm.bones[0] = makeBone(pose.wrist, pose.elbow - pose.wrist, back);
    arm.bones[1] = makeBone(pose.wrist, ahead, back);
    for (int i = 0; i < 4; ++i)
    {
        const Finger& finger = fingers[i];
        glm::vec4* joints = arm.joints + i * jointCount;
        glm::vec3 position = place(finger.knuckle.x, finger.knuckle.y, finger.knuckle.z);
        joints[0] = glm::vec4(place(0.55f * finger.knuckle.x, 0.0f, 0.010f), 0.0105f);
        joints[1] = glm::vec4(position, 0.0104f * finger.thickness);

        // Each finger moves a little by itself, and curls more towards the little one.
        const float own = 0.05f * std::sin(static_cast<float>(time) * 1.3f + 1.1f * static_cast<float>(i) +
                                           (left ? 2.0f : 0.0f));
        const float fan = finger.outwards * (0.25f + 0.75f * pose.spread);
        const glm::vec3 straight = glm::normalize(ahead + fan * across);
        float bend = 0.55f * pose.curl;
        for (int part = 0; part < 3; ++part)
        {
            const glm::vec3 direction = straight * std::cos(bend) - back * std::sin(bend);
            const glm::vec3 up = back * std::cos(bend) + straight * std::sin(bend);
            arm.bones[firstFingerBone + i * bonesPerFinger + part] = makeBone(position, direction, up);
            position += finger.lengths[part] * direction;
            const float thickness[] = {0.0087f, 0.0077f, 0.0063f};
            joints[part + 2] = glm::vec4(position, thickness[part] * finger.thickness);
            arm.nails[i] = up;
            bend += pose.curl * (0.85f + 0.16f * static_cast<float>(i)) + own;
        }
    }

    // The thumb folds across the palm instead of into it.
    const float fold = std::min(0.6f * pose.curl, 0.75f);
    glm::vec4* thumb = arm.joints + 4 * jointCount;
    const glm::vec3 out = glm::normalize(-0.62f * across * (1.0f + 0.5f * pose.spread) - 0.18f * back + 0.80f * ahead);
    const glm::vec3 in = glm::normalize(ahead + 0.7f * across - 0.55f * back);
    const glm::vec3 middle = glm::normalize(glm::mix(out, in, 0.25f + 0.55f * fold));
    const glm::vec3 last = glm::normalize(glm::mix(out, in, 0.30f + 0.90f * fold));
    glm::vec3 position = place(-0.012f, -0.006f, 0.010f);
    thumb[0] = glm::vec4(position, 0.0120f);
    thumb[1] = glm::vec4(position += 0.022f * out, 0.0145f);
    thumb[2] = glm::vec4(position += 0.026f * out, 0.0125f);
    thumb[3] = glm::vec4(position += 0.032f * middle, 0.0105f);
    thumb[4] = glm::vec4(position += 0.025f * last, 0.0084f);
    arm.nails[4] = glm::normalize(back * 0.8f - across * 0.6f);
    glm::mat4* thumbBones = arm.bones + firstFingerBone + 4 * bonesPerFinger;
    thumbBones[0] = makeBone(glm::vec3(thumb[0]), out, arm.nails[4]);
    thumbBones[1] = makeBone(glm::vec3(thumb[2]), middle, arm.nails[4]);
    thumbBones[2] = makeBone(glm::vec3(thumb[3]), last, arm.nails[4]);
    arm.nails[4] = glm::normalize(arm.nails[4] - last * glm::dot(arm.nails[4], last));

    arm.wrist = glm::vec4(pose.wrist, 0.0190f);
    arm.elbow = glm::vec4(pose.elbow, 0.0410f);

    if (left)
    {
        for (glm::vec4& joint : arm.joints)
        {
            joint.x = -joint.x;
        }
        for (glm::vec3& nail : arm.nails)
        {
            nail.x = -nail.x;
        }
        arm.wrist.x = -arm.wrist.x;
        arm.elbow.x = -arm.elbow.x;
        arm.back.x = -arm.back.x;
        for (glm::mat4& bone : arm.bones)
        {
            bone = glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, 1.0f, 1.0f)) * bone;
        }
    }
    return arm;
}

// The pose the mesh is made in: fingers stretched and apart, so that none melt together.
Arm restingArm()
{
    Pose pose = makePose(Motion(), glm::vec2(0.0f), 0.0, false);
    pose.curl = 0.12f;
    pose.spread = 1.0f;
    return makeArm(pose, 0.0, false);
}

// Distance to a rod that is a.w thick at one end and b.w at the other.
float rod(const glm::vec3& p, const glm::vec4& a, const glm::vec4& b)
{
    const glm::vec3 along(b - a);
    const float part = glm::clamp(glm::dot(p - glm::vec3(a), along) / glm::dot(along, along), 0.0f, 1.0f);
    return glm::length(p - glm::vec3(a) - part * along) - glm::mix(a.w, b.w, part);
}

// The smaller of two distances, with a rounded seam about "size" wide.
float melt(float a, float b, float size)
{
    const float h = std::max(size - std::abs(a - b), 0.0f) / size;
    return std::min(a, b) - 0.25f * h * h * size;
}

// Hand and wrist, up to a little way into the sleeve. The formula is the one in
// hand_shape.glsl, which pulls every vertex back onto it when the hand has moved.
// u is the finger a vertex belongs to.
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

// The sleeve is a tube of cloth with folds, so it is laid out in rings.
// u is the angle around the arm, and v how far it is from the cuff.
MeshData makeSleeve(const Arm& arm)
{
    const glm::vec3 wrist(arm.wrist);
    const float size = glm::length(glm::vec3(arm.elbow) - wrist);
    const glm::vec3 along = (glm::vec3(arm.elbow) - wrist) / size;
    const glm::vec3 side = glm::normalize(glm::cross(along, arm.back));
    const glm::vec3 top = glm::cross(side, along);
    const auto radiusAt = [size](float place, float angle)
    {
        const float way = place / size;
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
    const float cuff = sleeveStart * size;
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
    for (float place = cuff + 0.004f; place < 1.2f * size; place += 0.004f)
    {
        rings.push_back({place, thickness, 1.0f});
    }

    MeshData mesh;
    const int around = 48;
    for (const Ring& ring : rings)
    {
        for (int i = 0; i <= around; ++i)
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

// Pulls a value towards its goal like a spring with some friction. A soft spring lags
// behind and swings past a little, which is what makes a movement look relaxed.
template <typename Value>
void spring(Value& value, Value& speed, const Value& goal, float stiffness, float friction, float seconds)
{
    const int pieces = 4;
    const float h = seconds / static_cast<float>(pieces);
    for (int i = 0; i < pieces; ++i)
    {
        speed += (stiffness * (goal - value) - friction * speed) * h;
        value += speed * h;
    }
}

} // namespace

Hands::Hands()
    : programs({"hand_shape.glsl", "hands.vert"},
               {"look.glsl", "ground.glsl", "sand.glsl", "trees.glsl", "hand_shape.glsl", "hands.frag"}),
      newSkin(std::async(std::launch::async, []
      {
          return makeSkin(restingArm());
      }))
{
    // At rest until the first update().
    for (int i = 0; i < 2; ++i)
    {
        poses[i] = makePose(motion, sway, time, i == 0);
    }
}

Hands::~Hands()
{
    destroyMesh(skin);
    destroyMesh(sleeve);
}

void Hands::update(const Motion& newMotion, const glm::vec2& look, float seconds)
{
    motion = newMotion;
    time += static_cast<double>(seconds);

    const glm::vec2 speed = look / std::max(seconds, 1e-3f);
    const glm::vec2 goal = glm::clamp(0.012f * speed, glm::vec2(-0.045f), glm::vec2(0.045f));
    sway += (goal - sway) * (1.0f - std::exp(-9.0f * seconds));

    // The movement travels outwards: the elbow leads, then the wrist, the hand and
    // finally the fingers.
    for (int i = 0; i < 2; ++i)
    {
        const Pose wanted = makePose(motion, sway, time, i == 0);
        Pose& pose = poses[i];
        Pose& speeds = poseSpeeds[i];
        spring(pose.elbow, speeds.elbow, wanted.elbow, 420.0f, 36.0f, seconds);
        spring(pose.wrist, speeds.wrist, wanted.wrist, 300.0f, 27.0f, seconds);
        spring(pose.pointing, speeds.pointing, wanted.pointing, 130.0f, 17.0f, seconds);
        spring(pose.back, speeds.back, wanted.back, 110.0f, 17.0f, seconds);

        // Air drags the fingers: they close when the hand goes up and open when it drops.
        const float drag = glm::clamp(0.45f * speeds.wrist.y, -0.16f, 0.16f);
        spring(pose.curl, speeds.curl, wanted.curl + drag, 75.0f, 13.0f, seconds);
        spring(pose.spread, speeds.spread, wanted.spread, 60.0f, 13.0f, seconds);
        pose.curl = std::max(pose.curl, 0.02f);
    }
}

// The hands' weave is made this many times bigger, as thick as branches, and then shrunk.
static const float moldScale = 6.0f;

// A stem of mold through some points of an arm. The w of a point is its thickness.
static StemPath stemThrough(const std::vector<glm::vec4>& corners, const glm::vec3& back, int number, int levels)
{
    StemPath path;
    path.levels = levels;
    path.stem = number;
    path.parentDirection = glm::vec3(0.0f);
    glm::vec3 side = back;
    float along = 0.0f;
    const int pieces = 4;
    const int last = static_cast<int>(corners.size()) - 1;
    const auto cornerAt = [&](int i)
    {
        return corners[static_cast<std::size_t>(std::clamp(i, 0, last))];
    };
    for (int i = 0; i < last; ++i)
    {
        const glm::vec4 a = cornerAt(i - 1);
        const glm::vec4 b = cornerAt(i);
        const glm::vec4 c = cornerAt(i + 1);
        const glm::vec4 d = cornerAt(i + 2);
        for (int k = i == 0 ? 0 : 1; k <= pieces; ++k)
        {
            // A smooth curve through all points, and its direction (Catmull-Rom).
            const float t = static_cast<float>(k) / static_cast<float>(pieces);
            const glm::vec4 place = 0.5f * (2.0f * b + t * (c - a) + t * t * (2.0f * a - 5.0f * b + 4.0f * c - d) +
                                            t * t * t * (3.0f * b - a - 3.0f * c + d));
            const glm::vec3 slope(0.5f * (c - a + 2.0f * t * (2.0f * a - 5.0f * b + 4.0f * c - d) +
                                          3.0f * t * t * (3.0f * b - a - 3.0f * c + d)));
            const glm::vec3 direction = glm::normalize(slope);
            side = glm::normalize(side - direction * glm::dot(side, direction));
            StemPoint point;
            point.center = moldScale * glm::vec3(place);
            point.side = side;
            point.other = glm::cross(direction, side);
            point.radius = 0.50f * moldScale * glm::mix(b.w, c.w, t);
            along += path.points.empty() ? 0.0f : glm::distance(path.points.back().center, point.center);
            point.along = along;
            path.points.push_back(point);
        }
    }
    return path;
}

static void addMoldArm(const Arm& arm, bool left, Mold& mold)
{
    const int first = left ? 100 : 200;
    const glm::vec3 wrist(arm.wrist);
    const glm::vec3 toElbow = glm::vec3(arm.elbow) - wrist;
    std::vector<StemPath> stems;
    stems.push_back(stemThrough({arm.elbow, glm::mix(arm.elbow, arm.wrist, 0.5f), arm.wrist}, arm.back, first, 5));
    for (int i = 0; i < fingerCount; ++i)
    {
        // Every finger starts inside the forearm.
        const glm::vec4* joints = arm.joints + i * jointCount;
        const glm::vec3 beside = 0.45f * (glm::vec3(joints[0]) - wrist);
        std::vector<glm::vec4> corners = {glm::vec4(wrist + 0.22f * toElbow + 0.5f * beside, 0.7f * joints[0].w)};
        corners.insert(corners.end(), joints, joints + jointCount);
        stems.push_back(stemThrough(corners, arm.back, first + 1 + i, 6));

        // A berry on the fingertip, and small ones around it.
        const glm::vec3 tip(joints[jointCount - 1]);
        const glm::vec3 ahead = glm::normalize(tip - glm::vec3(joints[jointCount - 2]));
        const glm::vec3 across = glm::cross(ahead, arm.nails[i]);
        const float size = 1.25f * joints[jointCount - 1].w;
        const float shade = 0.13f + 0.17f * static_cast<float>(i);
        mold.berries.push_back({moldScale * (tip + 1.0f * size * ahead), moldScale * size, shade});
        mold.berries.push_back({moldScale * (tip - 0.6f * size * ahead + 1.05f * size * across), 0.50f * moldScale * size, shade + 0.31f});
        mold.berries.push_back({moldScale * (tip - 0.9f * size * ahead - 0.8f * size * across + 0.6f * size * arm.nails[i]),
                                0.38f * moldScale * size, shade + 0.05f});
    }
    weaveMold(stems, 0.32f, mold);
}

void Hands::drawMold(const Nature& nature, const Light& light, int width, int height)
{
    // Woven again in every frame, along the bent fingers.
    Mold mold;
    for (const bool left : {true, false})
    {
        addMoldArm(makeArm(poses[left ? 0 : 1], time, left), left, mold);
    }
    moldMesh.upload(mold, GL_STREAM_DRAW);

    const float tanHalfView = std::tan(verticalFieldOfView * 0.5f);
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const glm::mat4 projection = glm::perspective(verticalFieldOfView, aspect, 0.02f, 3.0f);
    const glm::mat4 same(1.0f);
    moldPainter.draw(moldMesh, Look::Dark, [&](GLuint program)
    {
        nature.use(program, Geometry::Flat);
        const auto location = [program](const char* name)
        {
            return glGetUniformLocation(program, name);
        };
        glUniformMatrix4fv(location("projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(location("model"), 1, GL_FALSE, glm::value_ptr(light.worldFromCamera));
        glUniformMatrix4fv(location("modelView"), 1, GL_FALSE, glm::value_ptr(same));
        glUniform1f(location("moldGlow"), light.moldGlow);
        glUniform1f(location("scale"), 1.0f / moldScale);
        glUniform1f(location("yaw"), 0.0f);
        glUniform1i(location("tree"), -1);  // none: these are hands
        glUniform1f(location("pixelSize"), 2.0f * tanHalfView / static_cast<float>(height));
    });
}

void Hands::draw(const Nature& nature, Look look, const Light& light, int width, int height)
{
    if (look == Look::Dark)
    {
        glViewport(0, 0, width, height);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDepthFunc(GL_LESS);
        drawMold(nature, light, width, height);
        return;
    }
    if (skin.vertexArray == 0)
    {
        skin = uploadMesh(newSkin.get());
        sleeve = uploadMesh(makeSleeve(restingArm()));
    }

    // Always in front of the world, even when we stand in a tree.
    glViewport(0, 0, width, height);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);

    const GLuint program = programs.use(look);
    nature.use(program, Geometry::Flat);
    const auto location = [program](const char* name)
    {
        return glGetUniformLocation(program, name);
    };
    const float tanHalfView = std::tan(verticalFieldOfView * 0.5f);
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    glUniformMatrix4fv(location("projection"), 1, GL_FALSE,
                       glm::value_ptr(glm::perspective(verticalFieldOfView, aspect, 0.02f, 3.0f)));
    glUniform1f(location("pixelSize"), 2.0f * tanHalfView / static_cast<float>(height));
    glUniformMatrix4fv(location("worldFromCamera"), 1, GL_FALSE, glm::value_ptr(light.worldFromCamera));
    glUniform3fv(location("sunDirection"), 1, glm::value_ptr(sunDirection));
    glUniform3fv(location("cameraSun"), 1, glm::value_ptr(light.cameraSun));
    glUniform3fv(location("cameraUp"), 1, glm::value_ptr(light.cameraUp));
    glUniform1i(location("treeShadows"), light.treeShadows ? 1 : 0);

    glm::mat4 toBones[boneCount];  // from the pose the mesh was made in
    const Arm resting = restingArm();
    for (int i = 0; i < boneCount; ++i)
    {
        toBones[i] = glm::inverse(resting.bones[i]);
    }
    for (const bool left : {true, false})
    {
        const Arm arm = makeArm(poses[left ? 0 : 1], time, left);
        glUniform4fv(location("joints"), fingerCount * jointCount, glm::value_ptr(arm.joints[0]));
        glUniform3fv(location("nails"), fingerCount, glm::value_ptr(arm.nails[0]));
        glUniform4fv(location("wrist"), 1, glm::value_ptr(arm.wrist));
        glUniform4fv(location("elbow"), 1, glm::value_ptr(arm.elbow));
        glUniform3fv(location("handBack"), 1, glm::value_ptr(arm.back));

        glm::mat4 bones[boneCount];
        for (int i = 0; i < boneCount; ++i)
        {
            bones[i] = arm.bones[i] * toBones[i];
        }
        glUniformMatrix4fv(location("bones"), boneCount, GL_FALSE, glm::value_ptr(bones[0]));

        glFrontFace(left ? GL_CW : GL_CCW);  // a mirror image turns its triangles around
        glUniform1i(location("cloth"), 0);
        skin.draw();
        glUniform1i(location("cloth"), 1);
        sleeve.draw();
    }
    glFrontFace(GL_CCW);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
}

} // namespace engine
