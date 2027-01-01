#pragma once

#include "engine/core/camera.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

#include <optional>

namespace engine
{

// An old computer on a post, overgrown with moss. It is placed like a tree, so it throws
// shadows and shows up in mirrors as well. Its screen shows Renderer::setScreen(), and faces
// along z.
TreeModel makeTerminal();

// The same one for the dark look: overgrown with mold instead of moss, with violet letters and
// without the button.
TreeModel makeMoldyTerminal();

// How wide the screen is compared to its height.
constexpr float terminalScreenShape = 340.0f / 267.0f;

// Where on the screen of a terminal the middle of our view is: from (0, 0) at the upper left
// to (1, 1). Beyond that we look past the screen. Empty if we are behind it or too far away to
// use it.
std::optional<glm::vec2> aimAtTerminal(const Camera& camera, const Tree& terminal);

// Whether that is the violet button on its keyboard.
bool aimsAtButton(const Camera& camera, const Tree& terminal);

// Whether that is the cable at its back, which only works from behind.
bool aimsAtCable(const Camera& camera, const Tree& terminal);

// How to have a good look at the cable and its plug.
struct CableView
{
    glm::dvec3 place;  // on the floor, where to stand, in units
    glm::dvec3 way;    // from our eye to the plug, in the camera's own frame
};
CableView beforeCable(const Camera& camera, const Tree& terminal);

} // namespace engine
