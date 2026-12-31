#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/nature.hpp"
#include "engine/core/walker.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Our own two hands in front of the camera, in the pretty and ugly looks.
class Hands
{
public:
    Hands();
    ~Hands();
    Hands(const Hands&) = delete;
    Hands& operator=(const Hands&) = delete;

    // "look" is how far we turned in this frame, in radians: left and up.
    void update(const Motion& motion, const glm::vec2& look, float seconds);

    // How one arm is held, in the camera's frame.
    struct Pose
    {
        glm::vec3 wrist{0.0f};
        glm::vec3 elbow{0.0f};
        glm::vec3 pointing{0.0f};  // where the fingers go when stretched
        glm::vec3 back{0.0f};      // out of the back of the hand
        float curl = 0.0f;         // radians per joint
        float spread = 0.0f;       // 0 closed to 1 wide open
    };

    struct Light
    {
        glm::mat4 worldFromCamera{1.0f};
        glm::vec3 cameraSun{0.0f, 1.0f, 0.0f};
        glm::vec3 cameraUp{0.0f, 1.0f, 0.0f};
        bool treeShadows = false;  // needs ordinary flat positions
    };
    void draw(const Nature& nature, Look look, const Light& light, int width, int height);

private:
    LookProgram programs;
    GLuint emptyVertexArray = 0;
    Motion motion;
    glm::vec2 sway{0.0f};  // the hands lag behind when we look around
    double time = 0.0;
    Pose poses[2];       // left, right
    Pose poseSpeeds[2];  // how fast each part of them changes
    bool posed = false;
};

} // namespace engine
