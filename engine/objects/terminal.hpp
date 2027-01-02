#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/mesh_data.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

#include <array>
#include <optional>
#include <vector>

namespace engine
{

// What the screens of all terminals show, and how brightly the things on them shine.
struct TerminalState
{
    GLuint screen = 0;      // a picture with mipmaps, or 0 while it is off
    std::array<float, 5> keys{};  // from 0 to 1, see aimsAtKey()
    float cable = 0.0f;     // the same for the cable
    float nearScreen = 0.0f;    // from 0 to 1, how far someone has come to read the screen. It bulges less then
    glm::vec3 unplugged{0.0f};  // how far its plug is from the socket, in the terminal's own frame. The cable follows
    float sinceSparks = -1.0f;  // seconds since they flew out of the socket, or below 0
    float glitch = 0.0f;    // from 0 to 1, how badly the picture is torn apart
    float power = 1.0f;     // below 1 the picture shrinks to a line and then to a dot, until it is gone at 0
    float alone = 0.0f;     // from 0 to 1, how little the glass shows of the light around it
    bool plain = false;     // white on black, the same in every look
};

// An old computer on a post, overgrown with moss. It is placed like a tree, so it throws
// shadows and shows up in mirrors as well. Its screen shows Renderer::setTerminals(), and faces
// along z.
TreeModel makeTerminal();

// The same one for the dark look: overgrown with mold instead of moss, with violet letters and
// without the coloured keys.
TreeModel makeMoldyTerminal();

// Only the computer itself, as if it was new, for places that draw it in their own way. It has no coloured keys either,
// and no post: it is for the desk of makeComputerDesk().
MeshData makeCleanTerminal();

// How wide the screen is compared to its height.
constexpr float terminalScreenShape = 340.0f / 267.0f;
constexpr float terminalScreenHalf = 0.36f;  // half its height, in units

// From the screen's own frame, with its middle at the origin and z towards us, to the terminal's.
glm::vec3 besideScreen(const glm::vec3& place);

// The boxes that its keyboard is made of, in the terminal's own frame: first the shelf, and then all keys.
struct KeyboardBox
{
    std::array<glm::vec3, 8> corners;  // the last four are those of its top. One bit of the number for each of right, up and out
    std::optional<int> key;            // one of the coloured ones, see aimsAtKey()
};
std::vector<KeyboardBox> keyboardBoxes();

// Where on the screen of a terminal the middle of our view is: from (0, 0) at the upper left
// to (1, 1). Beyond that we look past the screen. Empty if we are behind it or too far away to
// use it.
constexpr float terminalReach = 3.5f;  // units
std::optional<glm::vec2> aimAtTerminal(const Camera& camera, const Tree& terminal, float reach = terminalReach);

// Whether we look at its screen or its keyboard, even from farther away.
bool looksAtTerminal(const Camera& camera, const Tree& terminal);

// Which of the small coloured keys on its keyboard that is, if any: 0 white, 1 yellow, 2 green, 3 blue, 4 red.
std::optional<int> aimsAtKey(const Camera& camera, const Tree& terminal);

// Where our eye has to be for the screen to fill this "share" of the height of our view. "aspect" is
// the width of the view compared to its height.
struct ScreenView
{
    glm::dvec3 place;    // on the floor, in units
    double eyeHeight;
    glm::dvec4 middle;   // of the screen, in the world
};
ScreenView beforeScreen(Geometry geometry, const Tree& terminal, double share, double aspect);

// Where the corners of the screen are in the picture, see RenderSettings::brightCorners. Only if it is ahead of us.
std::array<glm::vec2, 4> screenCorners(const Camera& camera, const Tree& terminal, double aspect);

// Whether that is the cable at its back, which only works from behind.
bool aimsAtCable(const Camera& camera, const Tree& terminal);

// How to stand before the plug, so far away from it, and look at it or at something beside it. See TerminalState::unplugged.
struct CableView
{
    glm::dvec3 place;  // on the floor, where to stand, in units
    glm::dvec3 way;    // from our eye to the plug, in the camera's own frame
};
CableView beforeCable(const Camera& camera, const Tree& terminal, float distance, const glm::vec3& beside);
constexpr float plugHeight = 1.235f;  // above the floor, in units

} // namespace engine
