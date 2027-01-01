#include "engine/rendering/physarum_lab.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace engine
{

static const glm::dvec2 roomHalf(7.0, 7.0);  // along x and z; must match physarum_lab.glsl

PhysarumLab::PhysarumLab()
    : programs({"physarum_lab.glsl", "physarum_lab.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "sliding_door.glsl", "physarum_lab.frag"}),
      computerPrograms({"physarum_computer.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_computer.frag"}),
      computerMesh(uploadMesh(makeCleanTerminal()))
{
}

PhysarumLab::~PhysarumLab()
{
    destroyMesh(computerMesh);
}

Tree PhysarumLab::computer()
{
    return {{2.7f, 0.0f, 1.2f}, -0.55f, 1.0f, 0, glm::vec3(0.0f)};  // beside the way to the screen
}

void PhysarumLab::draw(const Camera& camera, GLuint mold, const MoldColor& color, GLuint computerScreen, int width, int height, float dimmed, float doorOpen)
{
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    const glm::mat4 view(camera.view());
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const Tree place = computer();
    const auto prepare = [&](LookProgram& looks)
    {
        const GLuint program = looks.use(Look::Simple);  // they have only this one
        setUniform(program, "view", view);
        setUniform(program, "projection", glm::perspective(verticalFieldOfView, aspect, 0.05f, 60.0f));
        setUniform(program, "eye", glm::vec3(glm::inverse(view)[3]));
        setTexture(program, "trail", 1, GL_TEXTURE_2D, mold);
        setUniform(program, "moldEmpty", color.empty);
        setUniform(program, "moldSome", color.some);
        setUniform(program, "moldMost", color.most);
        return program;
    };

    const GLuint computerProgram = prepare(computerPrograms);
    const glm::mat4 model = glm::rotate(glm::translate(glm::mat4(1.0f), place.position), place.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    setUniform(computerProgram, "model", model);
    setTexture(computerProgram, "screenPicture", 2, GL_TEXTURE_2D, computerScreen);
    computerMesh.draw();

    // The screen's case, and then the room around it.
    const GLuint program = prepare(programs);
    setUniform(program, "dimmed", dimmed);
    setUniform(program, "doorOpen", doorOpen);
    setUniform(program, "computerPlace", glm::vec2(place.position.x, place.position.z));
    const int cornersOfBox = 36;
    for (const int part : {1, 0})
    {
        setUniform(program, "part", part);
        emptyVertices.draw(cornersOfBox);
    }
}

glm::dvec2 PhysarumLab::walkable(glm::dvec2 place, float doorOpen)
{
    const double room = 1.15 * static_cast<double>(doorOpen) - 0.3;  // the door is in sliding_door.glsl
    const bool between = place.y > roomHalf.y - 0.35 && std::abs(place.x) < 1.15;  // the leaves
    if (room > 0.0 && place.y > roomHalf.y - 0.5 && (between || std::abs(place.x) < room))
    {
        return {glm::clamp(place.x, -room, room), glm::min(place.y, roomHalf.y + 0.6)};
    }
    const glm::dvec2 foot(static_cast<double>(computer().position.x), static_cast<double>(computer().position.z));
    const double around = 0.75;
    if (const double away = glm::distance(place, foot); away < around)
    {
        place = foot + around * (away > 1e-6 ? (place - foot) / away : glm::dvec2(0.0, 1.0));
    }
    const double margin = 0.5;
    const double toScreen = 1.0;
    return glm::clamp(place, glm::dvec2(margin - roomHalf.x, toScreen - roomHalf.y), roomHalf - margin);
}

bool PhysarumLab::isNearDoor(glm::dvec2 place)
{
    return glm::distance(place, glm::dvec2(0.0, roomHalf.y)) < 2.6;
}

bool PhysarumLab::isThroughDoor(glm::dvec2 place)
{
    return place.y > roomHalf.y + 0.05;
}

Camera PhysarumLab::entering()
{
    return Camera(Geometry::Flat, glm::dvec3(0.0, 0.0, roomHalf.y - 0.8), 0.08);
}

} // namespace engine
