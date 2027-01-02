#include "engine/core/walker.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

// Units and seconds. A unit is about a metre.
static const double eyeHeight = 1.7;
static const double runningShare = 1.8;  // of the walking speed
static const double gravity = 15.0;      // stronger than real, so jumps feel snappy
static const double jumpSpeed = 5.8;     // reaches about 1.1 units high
static const double graceTime = 0.12;    // forgives jumping slightly too early or late

static double groundUnder(const Camera& camera, const GroundShape& ground)
{
    const glm::vec3 place(camera.floorOffset());
    return ground ? static_cast<double>(ground(place.x, place.z)) : 0.0;
}

// How much of the way to a goal to go in this frame, whatever the frame rate.
static double approach(double rate, double seconds)
{
    return 1.0 - std::exp(-rate * seconds);
}

void Walker::stand(Camera& camera, const GroundShape& ground)
{
    *this = Walker();
    feet = groundUnder(camera, ground);
    grounded = true;
    camera.setEyeHeight(feet + eyeHeight);
}

void Walker::fly(Camera& camera, const glm::dvec3& step)
{
    camera.move(step);
    *this = Walker();
    feet = camera.eyeHeight() - eyeHeight;
    state.airborne = 0.6f;
}

void Walker::update(Camera& camera, const Input& input, const GroundShape& ground, double seconds)
{
    const double walkSpeed = input.gait.speed;
    const double runSpeed = runningShare * walkSpeed;

    // Pick up speed quickly on the ground, but steer only a little in the air.
    const glm::dvec3 wanted = input.direction * (input.run ? runSpeed : walkSpeed);
    velocity += (wanted - velocity) * approach(grounded ? 12.0 : 2.5, seconds);
    if (glm::length(velocity) < 0.01 && wanted == glm::dvec3(0.0))
    {
        velocity = glm::dvec3(0.0);  // come to a real stop, so the picture can sharpen
    }
    if (velocity != glm::dvec3(0.0))
    {
        camera.move(velocity * seconds);
    }

    jumpWanted = input.jump ? graceTime : jumpWanted - seconds;
    sinceGround = grounded ? 0.0 : sinceGround + seconds;
    if (jumpWanted > 0.0 && sinceGround < graceTime)
    {
        rise = jumpSpeed;
        grounded = false;
        jumpWanted = 0.0;
        sinceGround = graceTime;  // no second jump in the air
    }

    const double floor = groundUnder(camera, ground);
    smoothed *= 1.0 - approach(5.0, seconds);
    if (grounded)
    {
        const double most = 0.3;
        smoothed = std::clamp(smoothed + (1.0 - input.gait.bumps) * (feet - floor), -most, most);
        feet = floor;  // also sticks to the ground when walking downhill
        rise = 0.0;
    }
    else
    {
        feet += rise * seconds - 0.5 * gravity * seconds * seconds;
        rise -= gravity * seconds;
        if (feet <= floor && rise <= 0.0)
        {
            bendSpeed = std::min(-rise * 0.35, 4.0);
            feet = floor;
            rise = 0.0;
            grounded = true;
        }
        feet = std::max(feet, floor);
    }

    // The knees act as a damped spring. Small steps keep it stable at any frame rate.
    const int pieces = 8;
    for (int i = 0; i < pieces; ++i)
    {
        const double h = seconds / pieces;
        bendSpeed += (-170.0 * bend - 22.0 * bendSpeed) * h;
        bend += bendSpeed * h;
    }
    if (std::abs(bend) < 1e-4 && std::abs(bendSpeed) < 1e-3)
    {
        bend = bendSpeed = 0.0;
    }

    // Faster means longer steps as well as more of them.
    const double speed = glm::length(velocity);
    const double strideLength = 2.2 + 0.22 * speed;
    if (grounded)
    {
        state.stride = std::fmod(state.stride + glm::two_pi<double>() * speed * seconds / strideLength,
                                 glm::two_pi<double>());
    }
    const auto follow = [seconds](float& value, double goal, double rate)
    {
        value += static_cast<float>((goal - static_cast<double>(value)) * approach(rate, seconds));
    };
    follow(state.walking, grounded ? std::min(speed / walkSpeed, 1.0) : 0.0, 10.0);
    follow(state.running, std::clamp((speed - walkSpeed) / (runSpeed - walkSpeed), 0.0, 1.0), 7.0);
    follow(state.airborne, grounded ? 0.0 : 1.0, grounded ? 14.0 : 9.0);
    follow(state.rising, rise, 14.0);
    state.landing = static_cast<float>(bend);
    state.swing = static_cast<float>(input.gait.hands);
    if (state.walking < 1e-3f)
    {
        state.walking = 0.0f;
    }

    // The head dips a little with every step.
    const double bob = input.gait.bobbing * (0.022 + 0.022 * static_cast<double>(state.running)) *
                       static_cast<double>(state.walking) * std::cos(2.0 * state.stride);
    camera.setEyeHeight(feet + eyeHeight + smoothed + bob - input.gait.knees * bend);
}

const Motion& Walker::motion() const
{
    return state;
}

} // namespace engine
