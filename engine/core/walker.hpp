#pragma once

#include "engine/core/camera.hpp"

#include <glm/glm.hpp>

#include <functional>

namespace engine
{

// What the body is doing, for animating the hands.
struct Motion
{
    double stride = 0.0;    // radians; a left and a right step together are one full turn
    float walking = 0.0f;   // 0 standing to 1 walking
    float running = 0.0f;   // 0 walking to 1 running
    float airborne = 0.0f;  // 0 on the ground to 1 in the air
    float rising = 0.0f;    // speed upwards, in units per second
    float landing = 0.0f;   // how far the knees are bent after a fall, in units
    float swing = 1.0f;     // from 0 to 1, how much the hands swing as we walk, and lag behind as we turn
    float lowered = 0.0f;   // 1 to keep the hands down, out of sight; the walker leaves it at 0
};

// The height of the ground at a distance along x and z from the middle, in units. Leave it
// empty for the flat floor.
using GroundShape = std::function<float(float x, float z)>;

// How we walk. Less of it is easier for people who get dizzy.
struct Gait
{
    double speed = 5.0;    // units per second; running is faster in proportion
    double bobbing = 1.0;  // from 0 to 1, how much the head dips with every step
    double knees = 1.0;    // the same for how far we go down after a jump
    double bumps = 1.0;    // how much of uneven ground we feel at once; the rest comes slowly
    double hands = 1.0;    // see Motion::swing
};

// Moves a camera around on foot: walking, running, jumping and falling.
class Walker
{
public:
    struct Input
    {
        glm::dvec3 direction{0.0};  // length 1 or 0: +x right, -z forward
        bool run = false;
        bool jump = false;  // true only in the frame the key goes down
        Gait gait;
    };

    void update(Camera& camera, const Input& input, const GroundShape& ground, double seconds);

    // Put the feet on the ground, standing still.
    void stand(Camera& camera, const GroundShape& ground);

    // Call instead of update() while flying, so that we fall from there afterwards.
    void fly(Camera& camera, const glm::dvec3& step);

    const Motion& motion() const;

private:
    glm::dvec3 velocity{0.0};  // along the floor, in our own frame
    double feet = 0.0;         // height of the feet
    double smoothed = 0.0;     // how far our eyes are above where the ground wants them, because of Gait::bumps
    double rise = 0.0;         // speed upwards
    double jumpWanted = 0.0;   // seconds for which a jump key press still counts
    double sinceGround = 0.0;  // seconds since we last stood on something
    double bend = 0.0;         // knees after landing
    double bendSpeed = 0.0;
    bool grounded = false;
    Motion state;
};

} // namespace engine
