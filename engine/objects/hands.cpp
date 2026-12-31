#include "engine/objects/hands.hpp"

#include "engine/core/look.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

namespace
{

// Must match hands.frag.
const int fingerCount = 5;  // index, middle, ring, little finger, thumb
const int jointCount = 5;   // from the wrist to the fingertip

// One arm, in the camera's frame: +x right, +y up, -z forward. The w of each joint is
// how thick the finger is there.
struct Arm
{
    glm::vec4 joints[fingerCount * jointCount];
    glm::vec3 nails[fingerCount];  // which way each fingernail faces
    glm::vec4 wrist;
    glm::vec4 elbow;
    glm::vec3 back;  // out of the back of the hand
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
            position += finger.lengths[part] * direction;
            const float thickness[] = {0.0087f, 0.0077f, 0.0063f};
            joints[part + 2] = glm::vec4(position, thickness[part] * finger.thickness);
            arm.nails[i] = back * std::cos(bend) + straight * std::sin(bend);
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
    }
    return arm;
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
    : programs({"fullscreen.vert"}, {"look.glsl", "ground.glsl", "sand.glsl", "trees.glsl", "hands.frag"})
{
    glGenVertexArrays(1, &emptyVertexArray);

    // At rest until the first update().
    for (int i = 0; i < 2; ++i)
    {
        poses[i] = makePose(motion, sway, time, i == 0);
    }
}

Hands::~Hands()
{
    glDeleteVertexArrays(1, &emptyVertexArray);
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

void Hands::draw(const Nature& nature, Look look, const Light& light, int width, int height)
{
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const GLuint program = programs.use(look);
    nature.use(program, Geometry::Flat);
    const auto location = [program](const char* name)
    {
        return glGetUniformLocation(program, name);
    };
    const float tanHalfView = std::tan(verticalFieldOfView * 0.5f);
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    glUniform2f(location("halfView"), tanHalfView * aspect, tanHalfView);
    glUniform1f(location("pixelSize"), 2.0f * tanHalfView / static_cast<float>(height));
    glUniformMatrix4fv(location("worldFromCamera"), 1, GL_FALSE, glm::value_ptr(light.worldFromCamera));
    glUniform3fv(location("sunDirection"), 1, glm::value_ptr(sunDirection));
    glUniform3fv(location("cameraSun"), 1, glm::value_ptr(light.cameraSun));
    glUniform3fv(location("cameraUp"), 1, glm::value_ptr(light.cameraUp));
    glUniform1i(location("treeShadows"), light.treeShadows ? 1 : 0);
    glBindVertexArray(emptyVertexArray);

    for (const bool left : {true, false})
    {
        const Arm arm = makeArm(poses[left ? 0 : 1], time, left);
        glUniform4fv(location("joints"), fingerCount * jointCount, glm::value_ptr(arm.joints[0]));
        glUniform3fv(location("nails"), fingerCount, glm::value_ptr(arm.nails[0]));
        glUniform4fv(location("wrist"), 1, glm::value_ptr(arm.wrist));
        glUniform4fv(location("elbow"), 1, glm::value_ptr(arm.elbow));
        glUniform3fv(location("handBack"), 1, glm::value_ptr(arm.back));

        // The box around the arm, and the part of the screen it covers. The elbow can
        // be level with the eye, so points too close to it are moved ahead a little.
        glm::vec3 low = glm::min(glm::vec3(arm.wrist), glm::vec3(arm.elbow)) - 0.06f;
        glm::vec3 high = glm::max(glm::vec3(arm.wrist), glm::vec3(arm.elbow)) + 0.06f;
        for (const glm::vec4& joint : arm.joints)
        {
            low = glm::min(low, glm::vec3(joint) - 0.02f);
            high = glm::max(high, glm::vec3(joint) + 0.02f);
        }
        glUniform3fv(location("boxLow"), 1, glm::value_ptr(low));
        glUniform3fv(location("boxHigh"), 1, glm::value_ptr(high));
        glm::vec2 first(1.0f);
        glm::vec2 last(0.0f);
        for (int corner = 0; corner < 8; ++corner)
        {
            const float ahead = std::max(-(corner & 4 ? high.z : low.z), 0.03f);
            const glm::vec2 onScreen(0.5f + 0.5f * (corner & 1 ? high.x : low.x) / (ahead * tanHalfView * aspect),
                                     0.5f + 0.5f * (corner & 2 ? high.y : low.y) / (ahead * tanHalfView));
            first = glm::min(first, onScreen);
            last = glm::max(last, onScreen);
        }
        first = glm::clamp(first, 0.0f, 1.0f) * glm::vec2(width, height);
        last = glm::clamp(last, 0.0f, 1.0f) * glm::vec2(width, height);
        glEnable(GL_SCISSOR_TEST);
        glScissor(static_cast<GLint>(first.x), static_cast<GLint>(first.y),
                  static_cast<GLsizei>(std::max(last.x - first.x, 0.0f)) + 1,
                  static_cast<GLsizei>(std::max(last.y - first.y, 0.0f)) + 1);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
}

} // namespace engine
