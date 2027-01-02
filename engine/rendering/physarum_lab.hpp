#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/door_place.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

#include <array>
#include <string_view>

namespace engine
{

// Linear light, for the places without any mold, and what is added where there is some and where there is most.
struct MoldColor
{
    glm::vec3 empty{0.0f};
    glm::vec3 some{1.0f};
    glm::vec3 most{0.0f};
};

// A dim room without windows. A slime mold lives on the big screen ahead, along -z, which gives most of
// the light, and an old computer controls it. It really grows in a dish on a small desk, and the screen shows what the camera
// above it sees. Only in flat space, in units.
class PhysarumLab
{
public:
    PhysarumLab();
    ~PhysarumLab();
    PhysarumLab(const PhysarumLab&) = delete;
    PhysarumLab& operator=(const PhysarumLab&) = delete;

    static constexpr float screenShape = 1.6f;  // how wide it is compared to its height

    // The middle of the big screen, and half its width and height. Must match physarum_lab.glsl.
    static constexpr glm::dvec3 screenMiddle{0.0, 3.05, -6.82};
    static constexpr glm::dvec2 screenHalf{4.0, 2.5};

    // Where the computer stands, see terminal.hpp for how to use it.
    static Tree computer();
    static Tree desk();

    // "mold" is what the big screen shows, see Physarum::picture(), and "computerScreen" the small one. Only the green
    // of that counts. Both need mipmaps. "dimmed" is how dark it gets around the big screen, from 0 to 1. With "overCorridor" the
    // picture already has what we see through the open door, and it stays there.
    void draw(const Camera& camera, GLuint mold, const MoldColor& color, GLuint computerScreen, int width, int height, float dimmed = 0.0f, float doorOpen = 0.0f, bool overCorridor = false);

    // How far the computer and the camera are switched on, from 0 to 1.
    void setPower(float share);

    // How far someone has come to read the computer's screen, from 0 to 1. It bulges less then.
    void setNearScreen(float share);

    // The radio beside the computer. Its display shows a name of up to 8 capital letters, and is off without one. "glow" is from 0 to 1, for when
    // someone looks at it.
    static glm::dvec3 radio();
    void setRadio(std::string_view name, float glow);

    // The nearest place where we can walk. The door is behind us when we look at the screen. If it is open, from 0 to 1, that
    // leads a little way into it.
    static glm::dvec2 walkable(glm::dvec2 place, float doorOpen = 0.0f);
    static bool isNearDoor(glm::dvec2 place);
    static bool isThroughDoor(glm::dvec2 place);
    static DoorPlace doorPlace();

    // Someone who has just come in.
    static Camera entering();

private:
    LookProgram programs;
    LookProgram computerPrograms;
    LookProgram deskPrograms;
    Mesh computerMesh;
    Mesh deskMesh;
    Mesh glassMesh;
    Mesh radioMesh;
    Mesh computerDeskMesh;
    Mesh cordMesh;
    Mesh cordShadowMesh;
    EmptyVertices emptyVertices;
    float power = 1.0f;
    float nearScreen = 0.0f;
    std::array<int, 48> radioColumns{};  // of dots on its display, with one bit for each, from the top down
    bool radioIsOn = false;
    float radioGlow = 0.0f;
};

} // namespace engine
