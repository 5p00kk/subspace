#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

namespace engine
{

// A point on a thread of mold. See thread.vert for how they follow each other.
struct ThreadPoint
{
    glm::vec3 position;
    float radius;
    float glow;  // from 0 to 1, or below 0 for a glow in the air instead of a thread
    float along = 0.0f;  // the way from the start of the thread
};

struct Berry
{
    glm::vec3 position;
    float radius;
    float shade;  // from 0 to 1
};

struct Mold
{
    std::vector<ThreadPoint> threads;
    std::vector<Berry> berries;
};

// A point on the way along a stem, and two directions across it.
struct StemPoint
{
    glm::vec3 center{0.0f};
    glm::vec3 side{1.0f, 0.0f, 0.0f};
    glm::vec3 other{0.0f, 0.0f, 1.0f};
    float radius = 0.0f;
    float along = 0.0f;  // distance from the ground
};

// One piece of a stem. A stem that goes on keeps its number.
struct StemPath
{
    std::vector<StemPoint> points;
    int stem = 0;
    glm::vec3 parentDirection{0.0f, 1.0f, 0.0f};
    float parentRadius = 0.0f;
    int levels = 0;  // of knots in the weave, or 0 to choose by length. Fix it for what moves.
};

// A stem along a curve that cuts the corners. Each one needs its own number.
StemPath stemAlong(std::vector<glm::vec3> corners, float radius, int number);

// Where a leaf would be.
struct BerryPlace
{
    glm::vec3 stem;
    glm::vec3 direction;
    float length;  // of the leaf
};

// Weaves threads around the stems of a plant, and adds loose threads, roots and berries. The
// same stems always give the same mold.
Mold growMoldOn(const std::vector<StemPath>& paths, const std::vector<BerryPlace>& places);

// Only the weave, for something that moves: the same threads follow the stems wherever they
// go. Lower "detail" makes fewer threads. Adds to "mold".
void weaveMold(const std::vector<StemPath>& paths, float detail, Mold& mold);

} // namespace engine
