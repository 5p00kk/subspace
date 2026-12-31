#pragma once

#include "engine/core/look.hpp"
#include "engine/objects/lsystem.hpp"
#include "engine/rendering/scene.hpp"

#include <random>
#include <vector>

// The plant from lsystem.py, which is flat like a drawing.
engine::LSystem flatPlant();

// The same plant, but with leaves, and its branches grow to all sides.
engine::LSystem roundPlant();

enum class RandomKind
{
    Balanced,  // the same branches all around the stem
    Wild       // anything goes, as long as the brackets match
};

// A plant with a made-up rule for X.
engine::LSystem randomPlant(std::mt19937& random, RandomKind kind);

// Where the plant stands: in the middle, on the ground of that look.
std::vector<engine::Tree> plantPlaces(engine::Look look);

// What to make of the rules.
enum class Growth
{
    Tree,
    Mold
};
engine::TreeModel grow(const engine::LSystem& system, Growth growth);

// One plant and nothing else.
engine::Scene makePlantScene(const engine::LSystem& system, engine::Look look, Growth growth = Growth::Tree);
