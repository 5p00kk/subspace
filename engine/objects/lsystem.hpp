#pragma once

#include "engine/core/geometry.hpp"
#include "engine/objects/tree_model.hpp"

#include <map>
#include <string>

namespace engine
{

// Lets every piece of stem and every turn differ a little from the rules, like in nature. The
// differences follow a normal distribution. These are its standard deviations.
struct Variation
{
    float length = 0.0f;  // of a straight piece, compared to its usual length
    float angle = 0.0f;   // of a turn, in degrees
    unsigned seed = 1;    // the same one always gives the same plant
};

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
    float angle = 25.0f;       // degrees
    float step = 0.0f;         // how far F goes, in units; 0 for whatever fits, see fittingStep()
    float thickness = 0.014f;  // radius of the stem at the ground, compared to the plant's size
    float leafSize = 0.034f;   // length of a leaf, compared to the same
    Variation variation = {};
};

// The orders after all steps. Throws std::runtime_error, with a message for the user, if they
// get too long.
std::string expand(const LSystem& system);

// Grows the plant from the origin. The same rules and variation always give the same plant. Throws like
// expand(), and also if the brackets or angles are wrong or there is nothing to draw.
//
// In hyperbolic space the turtle walks along the straight lines of that space, and the plant
// must be drawn in it too. It is the same plant, with steps, stems and leaves of the same
// size. But there is more and more room the farther you go, so the branches spread out more,
// which shows once the plant is big.
TreeModel growPlant(const LSystem& system, Geometry geometry = Geometry::Flat);

// How far F must go for a plant that is 4.5 units tall or wide in flat space, if it follows its
// rules exactly. Throws like growPlant().
float fittingStep(const LSystem& system);

// The same plant as a pale mold, in flat space and always of the size that fits: every branch
// is a hollow weave of threads. Loose threads hang between the branches, and berries grow
// instead of leaves. Made for the dark look.
TreeModel growMold(const LSystem& system);

} // namespace engine
