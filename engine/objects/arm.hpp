#pragma once

#include "engine/core/walker.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Must match hand_shape.glsl and hands.vert.
constexpr int fingerCount = 5;  // index, middle, ring, little finger, thumb
constexpr int jointCount = 5;   // from the wrist to the fingertip
constexpr int boneCount = 17;   // forearm, hand, three in each finger and three in the thumb
constexpr int firstFingerBone = 2;
constexpr int bonesPerFinger = 3;
constexpr float sleeveStart = 0.17f;  // part of the way from the wrist to the elbow
constexpr float suitStart = 0.02f;    // the same for the space suit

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

// How one arm is held, in the camera's frame. Always the right one; the left one is its
// mirror image.
struct ArmPose
{
    glm::vec3 wrist{0.0f};
    glm::vec3 elbow{0.0f};
    glm::vec3 pointing{0.0f};  // where the fingers go when stretched
    glm::vec3 back{0.0f};      // out of the back of the hand
    float curl = 0.0f;         // radians per joint
    float spread = 0.0f;       // 0 closed to 1 wide open
    float pinch = 0.0f;        // 1 if the thumb presses against the middle finger
    float flick = 0.0f;        // 1 if that finger has slipped off and hit the palm
    float flat = 0.0f;         // 1 if the fingers lie side by side without gaps
    float slit = 0.0f;         // 1 if there is a gap in that, between the middle and the ring finger
};

// Part of the way from one to the other.
ArmPose blend(const ArmPose& a, const ArmPose& b, float part);

// What an arm would like to do. "sway" is how far it lags behind when we look around.
ArmPose makePose(const Motion& motion, const glm::vec2& sway, double time, bool left);

// The same arm while it snaps its fingers, some seconds after it began to.
ArmPose raiseToSnap(const ArmPose& pose, float seconds, float timeToClick);

// A flat hand over the eyes, with the palm to the face. "slit" is how far the fingers open to look through.
ArmPose coverEyes(float slit);

// The same arm while it taps the ash off a cigarette, some seconds after it began to.
constexpr float ashTaps[] = {0.55f, 0.85f};  // seconds until each tap
constexpr float ashTime = 1.45f;             // seconds for all of it
ArmPose tapAsh(const ArmPose& pose, float seconds);

// The same arm while it grabs a plug in the middle of our view and pulls it out, some seconds after it began to.
constexpr float plugTug = 0.62f;   // seconds until it tries for the first time
constexpr float plugOut = 0.86f;   // and until the plug gives way
constexpr float plugTime = 1.90f;  // seconds for all of it
ArmPose pullPlug(const ArmPose& pose, float seconds);

// Where that puts every joint and bone.
Arm makeArm(const ArmPose& pose, double time, bool left);

// The pose the mesh is made in: fingers stretched and apart, so that none melt together.
Arm restingArm();

} // namespace engine
