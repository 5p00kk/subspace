#pragma once

#include "engine/core/camera.hpp"

#include <glm/glm.hpp>

// Something flat to watch, that faces along z. Units.
struct FlatScreen
{
    glm::dvec3 middle{0.0};
    glm::dvec2 half{1.0};  // half its width and height
};

// Takes us in front of a screen in a room, so that it fills our view, and back to where we stood. Only in flat space.
class FullView
{
public:
    static bool looksAt(const engine::Camera& camera, const FlatScreen& screen);

    // Only goes there if we look at it.
    void enter(const engine::Camera& camera, const FlatScreen& screen);
    void leave();

    // Call once per frame, and do not move the camera besides as long as we are not free.
    void update(engine::Camera& camera, double aspect, double seconds);

    bool isFree() const;
    bool isInside() const;  // or on the way in

    // From 0 to 1, how far we are on the way in. The room should be as dark as that.
    float share() const;

private:
    struct Pose
    {
        glm::dvec3 eye{0.0};
        double yaw = 0.0;
        double pitch = 0.0;
    };
    static Pose poseOf(const engine::Camera& camera);

    FlatScreen screen;
    Pose before;
    double part = 0.0;  // of the time that it takes
    bool inside = false;
};
