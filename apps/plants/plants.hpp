#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/look.hpp"
#include "engine/objects/lsystem.hpp"
#include "engine/rendering/scene.hpp"

#include <random>
#include <vector>

// The plant from lsystem.py, which is flat like a drawing.
engine::LSystem flatPlant();

// The same plant, but with leaves, and its branches grow to all sides.
engine::LSystem roundPlant();

// Every branch forks into three just like it. In flat space they soon get in each other's way,
// but hyperbolic space has room for all of them.
engine::LSystem forkingPlant();

enum class RandomKind
{
    Balanced,  // the same branches all around the stem
    Wild       // anything goes, as long as the brackets match
};

// A plant with a made-up rule for X.
engine::LSystem randomPlant(std::mt19937& random, RandomKind kind);

// Where the plant stands: in the middle, on the ground of that look. It is followed by the
// terminal beside it. In the dark there is also a cord, on the other side.
std::vector<engine::Tree> plantPlaces(engine::Look look, bool withTerminal = true);

engine::Tree terminalPlace(engine::Look look);
engine::Tree cordPlace();

// The models that these use, besides the plant which is the first one.
std::vector<engine::TreeModel> makeFurniture();

// What to make of the rules.
enum class Growth
{
    Tree,
    Mold
};

// Mold only grows in flat space.
engine::TreeModel grow(const engine::LSystem& system, Growth growth, engine::Geometry geometry = engine::Geometry::Flat);

// One plant and nothing else.
engine::Scene makePlantScene(const engine::LSystem& system, engine::Look look, Growth growth = Growth::Tree);
