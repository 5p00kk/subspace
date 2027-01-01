#pragma once

#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/arm.hpp"

#include <glm/glm.hpp>

#include <functional>

namespace engine
{

// What our hands wear and hold. That depends on the look: in the jungle there is a cigarette in
// the right hand, and a gold ring with a green stone on the left one.
class HandThings
{
public:
    HandThings();
    ~HandThings();
    HandThings(const HandThings&) = delete;
    HandThings& operator=(const HandThings&) = delete;

    // Whether the right hand holds one.
    static bool hasCigarette(Look look);

    // Draw this after both hands. "sinceAsh" is for tapAsh(), or below 0. "prepare" gives a program what the hands get as well.
    void draw(Look look, const Arm& left, const Arm& right, double time, float sinceAsh, const std::function<void(GLuint)>& prepare);

private:
    void drawAsh(GLuint program, const glm::vec3& tip, double time, float sinceAsh);

    LookProgram programs;
    Mesh cigarette;
    Mesh ring;
    Mesh crumb;  // of ash

    // One group falls after each tap, in the camera's frame.
    struct Fall
    {
        glm::vec3 start{0.0f};
        double time = -100.0;  // when
    };
    Fall falls[2];
    float lastAsh = -1.0f;
};

} // namespace engine
