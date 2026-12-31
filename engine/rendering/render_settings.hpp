#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "engine/core/whirlpool.hpp"

#include <glm/glm.hpp>

namespace engine
{

// How to draw. All of it can change from one frame to the next.
struct RenderSettings
{
    Space space = Space::Flat;
    Look look = Look::Simple;
    bool showGrid = false;  // draw the floor tiles on the ground, not in the simple look
    bool showHands = true;  // not in the simple look

    float moldGlow = 1.0f;  // from 0 to 1, how bright everything is in the dark look

    // Wind
    Whirlpool whirlpool{0.6f, 0.0f, 1.5f};
    bool showWind = true;

    // Morphing space
    Morph morph;

    // Tumbling space. The moments are the proportions of a phone.
    glm::vec3 moments{0.25f, 1.0f, 1.2f};
    bool flatCopy = false;  // show the scene without the bending

    // Quality, where light bends
    float stepSize = 0.25f;      // smaller follows bent light more exactly, but is slower
    float resolution = 0.75f;    // rays per screen pixel, along each side
    bool autoResolution = true;  // choose it so that movement stays smooth
};

} // namespace engine
