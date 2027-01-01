#include "engine/rendering/physarum_lab.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <stdexcept>

namespace engine
{

static const glm::dvec2 roomHalf(7.0, 7.0);  // along x and z; must match physarum_lab.glsl

PhysarumLab::PhysarumLab()
    : programs({"physarum_lab.glsl", "physarum_lab.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_lab.frag"}),
      computerPrograms({"physarum_computer.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_computer.frag"}),
      computerMesh(uploadMesh(makeCleanTerminal()))
{
    glGenTextures(1, &texture);
    show(std::vector<std::uint8_t>(static_cast<std::size_t>(screenWidth * screenHeight), 0));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);  // only green can be seen on the computer
}

PhysarumLab::~PhysarumLab()
{
    glDeleteTextures(1, &texture);
    destroyMesh(computerMesh);
}

GLuint PhysarumLab::picture() const
{
    return texture;
}

Tree PhysarumLab::computer()
{
    return {{2.7f, 0.0f, 1.2f}, -0.55f, 1.0f, 0, glm::vec3(0.0f)};  // beside the way to the screen
}

void PhysarumLab::show(const std::vector<std::uint8_t>& picture)
{
    if (picture.size() != static_cast<std::size_t>(screenWidth * screenHeight))
    {
        throw std::runtime_error("the picture does not fit the screen of the physarum lab");
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, screenWidth, screenHeight, 0, GL_RED, GL_UNSIGNED_BYTE, picture.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glGenerateMipmap(GL_TEXTURE_2D);  // the coarse ones are the light that it throws into the room
}

void PhysarumLab::draw(const Camera& camera, GLuint computerScreen, int width, int height)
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
        setTexture(program, "trail", 1, GL_TEXTURE_2D, texture);
        return program;
    };

    const GLuint computerProgram = prepare(computerPrograms);
    const glm::mat4 model = glm::rotate(glm::translate(glm::mat4(1.0f), place.position), place.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    setUniform(computerProgram, "model", model);
    setTexture(computerProgram, "screenPicture", 2, GL_TEXTURE_2D, computerScreen);
    computerMesh.draw();

    // The screen's case, and then the room around it.
    const GLuint program = prepare(programs);
    setUniform(program, "computerPlace", glm::vec2(place.position.x, place.position.z));
    const int cornersOfBox = 36;
    for (const int part : {1, 0})
    {
        setUniform(program, "part", part);
        emptyVertices.draw(cornersOfBox);
    }
}

glm::dvec2 PhysarumLab::walkable(glm::dvec2 place)
{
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

} // namespace engine
