#include "engine/rendering/physarum_lab.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/mold_desk.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace engine
{

static const glm::dvec2 roomHalf(7.0, 7.0);  // along x and z; must match physarum_lab.glsl

static glm::mat4 modelOf(const Tree& thing)
{
    return glm::rotate(glm::translate(glm::mat4(1.0f), thing.position), thing.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
}

PhysarumLab::PhysarumLab()
    : programs({"physarum_lab.glsl", "physarum_lab.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "sliding_door.glsl", "physarum_lab.frag"}),
      computerPrograms({"physarum_computer.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_computer.frag"}),
      deskPrograms({"physarum_computer.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_desk.frag"}),
      computerMesh(uploadMesh(makeCleanTerminal())),
      deskMesh(uploadMesh(makeMoldDesk())),
      glassMesh(uploadMesh(makeMoldDeskGlass())),
      radioMesh(uploadMesh(makeMoldRadio())),
      computerDeskMesh(uploadMesh(makeComputerDesk())),
      cordMesh(uploadMesh(makeMoldCords(modelOf(desk()), modelOf(computer())))),
      cordShadowMesh(uploadMesh(makeMoldCordShadows(modelOf(desk()), modelOf(computer()))))
{
}

PhysarumLab::~PhysarumLab()
{
    destroyMesh(cordShadowMesh);
    destroyMesh(cordMesh);
    destroyMesh(computerDeskMesh);
    destroyMesh(radioMesh);
    destroyMesh(glassMesh);
    destroyMesh(deskMesh);
    destroyMesh(computerMesh);
}

Tree PhysarumLab::computer()
{
    return {{2.7f, 0.0f, 1.2f}, -0.55f, 1.0f, 0, glm::vec3(0.0f)};  // beside the way to the screen
}

Tree PhysarumLab::desk()
{
    return {{-2.3f, 0.0f, 1.6f}, 0.55f, 1.0f, 0, glm::vec3(0.0f)};  // on the other side
}

void PhysarumLab::setNearScreen(float share)
{
    nearScreen = share;
}

static glm::mat4 radioModel()
{
    return modelOf(PhysarumLab::computer()) * moldRadioOnDesk();
}

glm::dvec3 PhysarumLab::radio()
{
    return glm::dvec3(radioModel() * glm::vec4(moldRadioFront(), 1.0f));
}

void PhysarumLab::setRadio(std::string_view name, float glow)
{
    // Five columns for each letter, and only those that our stations need.
    static const std::map<char, std::array<int, 5>> letters = {
        {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}}, {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}}, {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}}, {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
        {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}}, {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}}, {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}}, {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}}, {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
        {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}}, {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}}, {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
        {'-', {0x08, 0x08, 0x08, 0x08, 0x08}}};
    radioGlow = glow;
    radioIsOn = !name.empty();
    radioColumns.fill(0);
    const std::size_t apart = 6;
    name = name.substr(0, radioColumns.size() / apart);
    std::size_t column = (radioColumns.size() - apart * name.size() + 1) / 2;
    for (const char letter : name)
    {
        if (const auto found = letters.find(letter); found != letters.end())
        {
            std::copy(found->second.begin(), found->second.end(), radioColumns.begin() + static_cast<std::ptrdiff_t>(column));
        }
        column += apart;
    }
}

void PhysarumLab::setPower(float share)
{
    power = share;
}

void PhysarumLab::draw(const Camera& camera, GLuint mold, const MoldColor& color, GLuint computerScreen, int width, int height, float dimmed, float doorOpen, bool overCorridor)
{
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(overCorridor ? GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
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
    setUniform(computerProgram, "model", modelOf(place));
    setUniform(computerProgram, "power", power);
    setUniform(computerProgram, "screenNear", nearScreen);
    setTexture(computerProgram, "screenPicture", 2, GL_TEXTURE_2D, computerScreen);
    computerMesh.draw();

    // The camera only works while there is something to see.
    const bool grows = color.some != glm::vec3(0.0f) || color.most != glm::vec3(0.0f);
    const auto prepareDesk = [&](const glm::mat4& model)
    {
        const GLuint program = prepare(deskPrograms);
        setUniform(program, "model", model);
        setUniform(program, "lampPower", (grows ? 1.0f : 0.35f) * power * (1.0f - dimmed));
        setUniform(program, "recording", grows ? 1.0f : 0.0f);
        setUniforms(program, "radioColumns", std::span<const int>(radioColumns));
        setUniform(program, "radioLight", (radioIsOn ? 1.0f : 0.0f) * (1.0f - dimmed));
        setUniform(program, "radioGlow", radioGlow);
    };
    prepareDesk(modelOf(desk()));
    deskMesh.draw();
    prepareDesk(radioModel());
    radioMesh.draw();
    prepareDesk(modelOf(place));
    computerDeskMesh.draw();
    prepareDesk(glm::mat4(1.0f));
    cordMesh.draw();

    // The screen's case, and then the room around it.
    const GLuint program = prepare(programs);
    setUniform(program, "dimmed", dimmed);
    setUniform(program, "doorOpen", doorOpen);
    const glm::vec4 middle = modelOf(place) * glm::vec4(computerDeskMiddle.x, 0.0f, computerDeskMiddle.y, 1.0f);
    setUniform(program, "computerDeskPlace", glm::vec2(middle.x, middle.z));
    setUniform(program, "computerDeskYaw", place.yaw);
    setUniform(program, "computerDeskHalf", computerDeskHalf);
    setUniform(program, "deskPlace", glm::vec2(desk().position.x, desk().position.z));
    setUniform(program, "deskYaw", desk().yaw);
    const int cornersOfBox = 36;

    // From the corridor we look in through the wall with the door. In the door that wall is closer than the near plane.
    glEnable(GL_DEPTH_CLAMP);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const int part : {1, 0})
    {
        setUniform(program, "part", part);
        emptyVertices.draw(cornersOfBox);
    }
    glDisable(GL_DEPTH_CLAMP);
    glDepthMask(GL_FALSE);
    prepareDesk(glm::mat4(1.0f));
    cordShadowMesh.draw();
    prepareDesk(modelOf(desk()));
    glassMesh.draw();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

glm::dvec2 PhysarumLab::walkable(glm::dvec2 place, float doorOpen)
{
    const double room = 1.15 * static_cast<double>(doorOpen) - 0.3;  // the door is in sliding_door.glsl
    const bool between = place.y > roomHalf.y - 0.35 && std::abs(place.x) < 1.15;  // the leaves
    if (room > 0.0 && place.y > roomHalf.y - 0.5 && (between || std::abs(place.x) < room))
    {
        return {glm::clamp(place.x, -room, room), glm::min(place.y, roomHalf.y + 0.6)};
    }
    const glm::dvec2 foot(static_cast<double>(desk().position.x), static_cast<double>(desk().position.z));
    const double around = 0.75;
    if (const double away = glm::distance(place, foot); away < around)
    {
        place = foot + around * (away > 1e-6 ? (place - foot) / away : glm::dvec2(0.0, 1.0));
    }

    // Around the large desk, whose corners are round for us.
    const glm::dmat4 model(modelOf(computer()));
    const glm::dvec4 inFrame = glm::inverse(model) * glm::dvec4(place.x, 0.0, place.y, 1.0);
    const glm::dvec2 middle(computerDeskMiddle);
    const glm::dvec2 half(computerDeskHalf);
    glm::dvec2 from = glm::dvec2(inFrame.x, inFrame.z) - middle;
    const glm::dvec2 nearest = glm::clamp(from, -half, half);
    const double beside = 0.30;
    if (const double away = glm::distance(from, nearest); away < beside)
    {
        if (away > 1e-6)
        {
            from = nearest + beside / away * (from - nearest);
        }
        else
        {
            const glm::dvec2 deep = half - glm::abs(from);  // we are inside, so out on the closest side
            const int side = deep.x < deep.y ? 0 : 1;
            from[side] = (from[side] < 0.0 ? -1.0 : 1.0) * (half[side] + beside);
        }
        const glm::dvec4 outside = model * glm::dvec4(from.x + middle.x, 0.0, from.y + middle.y, 1.0);
        place = {outside.x, outside.z};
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
    return place.y > roomHalf.y;
}

DoorPlace PhysarumLab::doorPlace()
{
    return {{0.0, roomHalf.y}, {0.0, 1.0}};
}

Camera PhysarumLab::entering()
{
    return Camera(Geometry::Flat, glm::dvec3(0.0, 0.0, roomHalf.y - 0.8), 0.08);
}

} // namespace engine
