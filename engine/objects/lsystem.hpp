#pragma once

#include "engine/objects/tree_model.hpp"

#include <map>
#include <string>

namespace engine
{

// A plant described by rules (an L-system). It starts as the axiom, and every step replaces
// each symbol that has a rule. The result is then read from left to right as orders for a
// turtle that starts on the ground, facing up:
//
//     F      go forward and leave a piece of stem
//     L      leave a leaf that points forward
//     + -    turn left, right
//     & ^    tilt down, up
//     \ /    roll left, right
//     |      turn around
//     [ ]    remember this place, go back to it
//
// A turn can have its own angle, in degrees: /(120). All other symbols do nothing. A plant
// that only uses F, L, +, -, | and brackets is flat.
//
// How thick each stem is follows from its Horton-Strahler order: the fewer times it forks
// into equal branches, the thinner it is.
struct LSystem
{
    std::string axiom;
    std::map<char, std::string> rules;
    int steps = 0;
    float angle = 25.0f;     // degrees
    float thickness = 0.014f;  // radius of the stem at the ground, compared to the plant's size
    float leafSize = 0.034f;    // length of a leaf, compared to the same
};

// The orders after all steps. Throws std::runtime_error, with a message for the user, if they
// get too long.
std::string expand(const LSystem& system);

// Grows the plant from the origin, 4.5 units tall or wide. The same rules always give
// the same plant. Throws like expand(), and also if the brackets or angles are wrong or there
// is nothing to draw.
TreeModel growPlant(const LSystem& system);

// The same plant as a pale mold: every branch is a hollow weave of threads. Loose threads hang
// between the branches, and berries grow instead of leaves. Made for the dark look.
TreeModel growMold(const LSystem& system);

} // namespace engine
