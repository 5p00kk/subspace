#pragma once

#include "engine/core/geometry.hpp"

namespace engine
{

enum class Space
{
    Flat,
    Hyperbolic,
    Wind,    // light is carried along by a whirlpool, see whirlpool.hpp
    Morph    // curved differently in each direction, see Morph
};
constexpr int spaceCount = 4;

// See shaders/morph.glsl.
struct Morph
{
    float shape = 0.0f;      // 1 hyperbolic, 0 H2 x R, -1 Sol
    float strength = 0.10f;  // how strongly space curves; 0 is flat
};

// Wind and morphing space use ordinary flat positions; only the light bends.
inline Geometry geometryOf(Space space)
{
    return space == Space::Hyperbolic ? Geometry::Hyperbolic : Geometry::Flat;
}

} // namespace engine
