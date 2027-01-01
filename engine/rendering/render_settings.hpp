#pragma once

#include "engine/core/look.hpp"
#include "engine/core/space.hpp"
#include "engine/core/whirlpool.hpp"
#include "engine/objects/curtain.hpp"

#include <glm/glm.hpp>

#include <array>
#include <optional>

namespace engine
{

// How to draw. All of it can change from one frame to the next.
struct RenderSettings
{
    Space space = Space::Flat;
    Look look = Look::Simple;
    float bend = 0.0f;      // in flat space: how much of it is seen as hyperbolic already, see project.glsl
    bool showGrid = false;  // draw the floor tiles on the ground, not in the simple look
    bool showHands = true;  // not in the simple look

    float moldGlow = 1.0f;      // from 0 to 1, how bright everything is in the dark look
    float terminalGlow = 1.0f;  // but a terminal has its own brightness there

    bool showTerminals = true;

    // What we can use in the lab and the dark, see lab.hpp
    float switchGlow = 0.0f;  // from 0 to 1, how brightly the light switch shines
    float doorOpen = 0.0f;    // and how far the lab's door is open
    float cordGlow = 0.0f;    // the same for the cord, which is at least as bright as the mold
    float cordPull = 0.0f;    // units it is pulled down

    // From 0 to 1, how much of all light is gone. Then a curtain may hang there, not where light bends.
    float outage = 0.0f;
    std::optional<Curtain> curtain;

    // Wind
    Whirlpool whirlpool{0.6f, 0.0f, 1.5f};
    bool showWind = true;

    // Morphing space
    Morph morph;

    // Quality, where light bends
    float stepSize = 0.25f;      // smaller follows bent light more exactly, but is slower
    float resolution = 0.75f;    // rays per screen pixel, along each side
    bool autoResolution = true;  // choose it so that movement stays smooth

    // Laid over the finished picture
    float black = 0.0f;     // from 0 to 1, how much of it is lost in the dark
    float blackAround = 0.0f;  // the same, but leaves out the area between these corners. At 2 the frame beside it is black too
    std::array<glm::vec2, 4> brightCorners{};  // counterclockwise from the lower left, from -1 to 1 across the picture
    bool blackout = false;  // nothing is seen at all

    // While we change to another space, see warp.frag. "warping" has to be on since before "remains"
    // is used, so that there is a picture to remain.
    bool warping = false;
    float waveAge = 0.0f;
    float waveStrength = 0.0f;
    float rush = 0.0f;
    float gray = 0.0f;
    float remains = 0.0f;
};

} // namespace engine
