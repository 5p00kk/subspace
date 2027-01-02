#include "engine/objects/arm.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

ArmPose blend(const ArmPose& a, const ArmPose& b, float part)
{
    return {glm::mix(a.wrist, b.wrist, part),       glm::mix(a.elbow, b.elbow, part),
            glm::mix(a.pointing, b.pointing, part), glm::mix(a.back, b.back, part),
            glm::mix(a.curl, b.curl, part),         glm::mix(a.spread, b.spread, part),
            glm::mix(a.pinch, b.pinch, part),       glm::mix(a.flick, b.flick, part),
            glm::mix(a.flat, b.flat, part),         glm::mix(a.slit, b.slit, part)};
}

ArmPose makePose(const Motion& motion, const glm::vec2& sway, double time, bool left)
{
    const ArmPose relaxed = {{0.175f, -0.185f, -0.37f}, {0.33f, -0.36f, -0.06f},
                          {-0.02f, 0.30f, -1.0f},    {0.22f, 1.0f, 0.30f}, 0.26f, 0.40f};
    const ArmPose fist = {{0.170f, -0.165f, -0.35f}, {0.31f, -0.36f, -0.08f},
                       {-0.12f, 0.50f, -1.0f},    {0.65f, 0.80f, 0.40f}, 1.20f, 0.0f};
    const ArmPose leap = {{0.245f, -0.120f, -0.39f}, {0.38f, -0.33f, -0.08f},
                       {0.10f, 0.50f, -1.0f},    {0.20f, 1.0f, 0.50f}, 0.13f, 1.0f};

    ArmPose pose = blend(relaxed, fist, motion.running * motion.walking);
    pose = blend(pose, leap, motion.airborne);

    // The arms swing against each other, one forward while the other goes back.
    const float side = left ? glm::pi<float>() : 0.0f;
    const float phase = static_cast<float>(motion.stride) + side;
    const float swing = motion.swing * motion.walking * glm::mix(0.030f, 0.075f, motion.running);
    const float lift = 0.45f * swing;
    pose.wrist += glm::vec3(-0.45f * swing * std::sin(phase - 0.3f),
                            lift * (std::sin(phase + 0.4f) - 0.35f * std::cos(2.0f * phase)),
                            -swing * std::sin(phase));
    pose.elbow += glm::vec3(0.0f, 0.3f * lift * std::sin(phase), -0.8f * swing * std::sin(phase));
    pose.wrist.y += 0.006f * motion.swing * motion.walking * std::cos(2.0f * phase);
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

    pose.wrist.y -= 0.22f * motion.lowered;
    pose.elbow.y -= 0.18f * motion.lowered;

    const glm::vec3 lag(left ? -sway.x : sway.x, -sway.y, 0.0f);
    pose.wrist += lag;
    pose.elbow += 0.5f * lag;
    return pose;
}

ArmPose raiseToSnap(const ArmPose& pose, float seconds, float timeToClick)
{
    const float up = glm::smoothstep(0.0f, 0.16f, seconds) * (1.0f - glm::smoothstep(timeToClick + 0.22f, timeToClick + 0.50f, seconds));
    if (up <= 0.0f)
    {
        return pose;
    }
    ArmPose raised = pose;
    raised.wrist = {0.115f, -0.095f, -0.36f};
    raised.elbow = {0.30f, -0.36f, -0.10f};
    raised.pointing = {-0.30f, 0.80f, -0.60f};
    raised.back = {0.55f, 0.45f, 0.65f};
    raised.curl = 0.55f;
    raised.spread = 0.1f;

    // The whole hand gives way a little when the finger lands.
    const float after = seconds - timeToClick;
    if (after > 0.0f)
    {
        raised.wrist += 0.030f * std::exp(-9.0f * after) * glm::vec3(0.3f, -1.0f, -0.4f);
    }
    ArmPose result = blend(pose, raised, up);
    result.pinch = up;
    result.flick = glm::smoothstep(-0.015f, 0.030f, after);
    return result;
}

ArmPose coverEyes(float slit)
{
    // So close that it hides everything. The gap between the fingers is straight ahead.
    ArmPose pose;
    pose.pointing = {-1.0f, 0.0f, 0.0f};
    pose.back = {0.0f, 0.0f, -1.0f};
    pose.wrist = {0.132f, 0.0022f, -0.044f};
    pose.elbow = pose.wrist + 0.39f * glm::normalize(glm::vec3(0.55f, -0.80f, 0.15f));
    pose.curl = 0.12f;
    pose.flat = 1.0f;
    pose.slit = slit;
    return pose;
}

// A bone that starts at "origin" and points along z.
static glm::mat4 makeBone(const glm::vec3& origin, const glm::vec3& along, const glm::vec3& up)
{
    const glm::vec3 z = glm::normalize(along);
    const glm::vec3 x = glm::normalize(glm::cross(up, z));
    return glm::mat4(glm::vec4(x, 0.0f), glm::vec4(glm::cross(z, x), 0.0f), glm::vec4(z, 0.0f),
                     glm::vec4(origin, 1.0f));
}

ArmPose tapAsh(const ArmPose& pose, float seconds)
{
    const float up = glm::smoothstep(0.0f, 0.35f, seconds) * (1.0f - glm::smoothstep(ashTime - 0.25f, ashTime + 0.1f, seconds));
    if (up <= 0.0f)
    {
        return pose;
    }

    // The hand rolls over so that the burning end is beside it, with nothing below.
    ArmPose tipped = pose;
    tipped.wrist = {0.165f, -0.095f, -0.37f};
    tipped.elbow = {0.32f, -0.35f, -0.08f};
    tipped.pointing = {-0.30f, 0.12f, -1.0f};
    tipped.back = {-1.0f, 0.02f, -0.25f};
    for (const float tap : ashTaps)
    {
        // A quick jerk down. It starts early because the arm lags behind.
        const float part = (seconds - tap + 0.05f) / 0.05f;
        const float jerk = std::exp(-part * part);
        tipped.wrist.y -= 0.060f * jerk;
        tipped.pointing.y -= 1.0f * jerk;
    }
    return blend(pose, tipped, up);
}

ArmPose pullPlug(const ArmPose& pose, float seconds)
{
    const float up = glm::smoothstep(0.0f, 0.34f, seconds) * (1.0f - glm::smoothstep(1.25f, plugTime, seconds));
    if (up <= 0.0f)
    {
        return pose;
    }

    // From the right, with the back of the hand up, and the fingers close around it.
    ArmPose grip = pose;
    grip.wrist = {0.108f, 0.012f, -0.47f};
    grip.elbow = {0.36f, -0.25f, -0.15f};
    grip.pointing = {-0.75f, 0.10f, -0.70f};
    grip.back = {0.10f, 1.0f, 0.25f};
    grip.curl = glm::mix(0.10f, 0.92f, glm::smoothstep(0.36f, 0.54f, seconds));
    grip.spread = 0.25f * (1.0f - glm::smoothstep(0.30f, 0.50f, seconds));

    // It does not want to come out at first. All of this starts early because the arm lags behind.
    const float part = (seconds - plugTug + 0.03f) / 0.06f;
    grip.wrist += 0.045f * std::exp(-part * part) * glm::vec3(0.3f, -0.1f, 1.0f);

    ArmPose away = grip;
    away.wrist = {0.235f, -0.010f, -0.260f};
    away.elbow = {0.44f, -0.29f, 0.04f};
    away.pointing = {-0.45f, 0.45f, -0.80f};
    away.curl = glm::mix(0.92f, 0.20f, glm::smoothstep(plugOut + 0.14f, plugOut + 0.26f, seconds));  // and lets go of it
    away.spread = glm::smoothstep(plugOut + 0.14f, plugOut + 0.30f, seconds);
    return blend(pose, blend(grip, away, glm::smoothstep(plugOut - 0.07f, plugOut + 0.03f, seconds)), up);
}

Arm makeArm(const ArmPose& pose, double time, bool left)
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

    // While snapping, each finger is bent in its own way.
    const float middlePressed = 1.12f;
    const float bent[] = {0.38f, glm::mix(middlePressed, 1.62f, pose.flick), 1.30f, 1.40f};
    const auto curlOf = [&](int finger)
    {
        return glm::mix(pose.curl, bent[finger], pose.pinch);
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
        const float pressed = 0.0014f * pose.flat;  // against each other, which makes them wider
        joints[1] = glm::vec4(position, 0.0104f * finger.thickness + pressed);

        // Each finger moves a little by itself, and curls more towards the little one.
        const float own = 0.05f * std::sin(static_cast<float>(time) * 1.3f + 1.1f * static_cast<float>(i) +
                                           (left ? 2.0f : 0.0f));
        // Fingers get thinner, so they have to lean together to leave no gaps.
        const float together[] = {0.118f, 0.038f, -0.038f, -0.122f};
        const float apart[] = {0.008f, -0.072f, 0.072f, -0.012f};
        const float fan = glm::mix(finger.outwards * (0.25f + 0.75f * pose.spread), glm::mix(together[i], apart[i], pose.slit), pose.flat);
        const glm::vec3 straight = glm::normalize(ahead + fan * across);
        const float curl = curlOf(i);
        float bend = 0.55f * curl;
        for (int part = 0; part < 3; ++part)
        {
            const glm::vec3 direction = straight * std::cos(bend) - back * std::sin(bend);
            const glm::vec3 up = back * std::cos(bend) + straight * std::sin(bend);
            arm.bones[firstFingerBone + i * bonesPerFinger + part] = makeBone(position, direction, up);
            position += finger.lengths[part] * direction;
            const float thickness[] = {0.0087f, 0.0077f, 0.0063f};
            joints[part + 2] = glm::vec4(position, thickness[part] * finger.thickness + pressed);
            arm.nails[i] = up;
            bend += glm::mix(curl * (0.85f + 0.16f * static_cast<float>(i)) + own, curl, pose.flat);
        }
    }

    // The thumb folds across the palm instead of into it.
    const float fold = std::min(0.6f * pose.curl, 0.75f);
    glm::vec4* thumb = arm.joints + 4 * jointCount;
    glm::vec3 out = glm::normalize(-0.62f * across * (1.0f + 0.5f * pose.spread) - 0.18f * back + 0.80f * ahead);
    const glm::vec3 in = glm::normalize(ahead + 0.7f * across - 0.55f * back);
    glm::vec3 middle = glm::normalize(glm::mix(out, in, 0.25f + 0.55f * fold));
    glm::vec3 last = glm::normalize(glm::mix(out, in, 0.30f + 0.90f * fold));
    glm::vec3 position = place(-0.012f, -0.006f, 0.010f);
    if (pose.pinch > 0.0f)
    {
        // Reach for the tip of the middle finger, and slide past it once that is gone.
        const glm::vec3 reaching = glm::normalize(-0.42f * across - 0.55f * back + 0.72f * ahead);
        const glm::vec3 from = position + 0.048f * reaching;
        glm::vec3 tip = place(fingers[1].knuckle.x, fingers[1].knuckle.y, fingers[1].knuckle.z);
        float bend = 0.55f * middlePressed;
        for (const float length : fingers[1].lengths)
        {
            tip += length * (ahead * std::cos(bend) - back * std::sin(bend));
            bend += 1.01f * middlePressed;
        }
        const glm::vec3 beside = place(-0.022f, -0.030f, 0.104f);  // the side of the index finger
        glm::vec3 goal = glm::mix(tip - 0.012f * glm::normalize(tip - from), beside, pose.flick) - from;
        const float a = 0.032f;
        const float b = 0.025f;
        const float distance = glm::clamp(glm::length(goal), 0.012f, 0.999f * (a + b));
        goal = glm::normalize(goal);

        // Two bones of known length: the joint between them bends away from the palm.
        const float along = (a * a - b * b + distance * distance) / (2.0f * distance);
        const glm::vec3 away = -across - 0.6f * back;
        const glm::vec3 sideways = glm::normalize(away - goal * glm::dot(away, goal));
        const glm::vec3 joint = along * goal + std::sqrt(std::max(a * a - along * along, 0.0f)) * sideways;
        out = glm::normalize(glm::mix(out, reaching, pose.pinch));
        middle = glm::normalize(glm::mix(middle, joint / a, pose.pinch));
        last = glm::normalize(glm::mix(last, (distance * goal - joint) / b, pose.pinch));
    }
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

Arm restingArm()
{
    ArmPose pose = makePose(Motion(), glm::vec2(0.0f), 0.0, false);
    pose.curl = 0.12f;
    pose.spread = 1.0f;
    return makeArm(pose, 0.0, false);
}

} // namespace engine
