#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/look.hpp"
#include "engine/core/walker.hpp"

#include <glm/glm.hpp>

// For people who get dizzy when the picture moves and they do not. Without changes it is the usual way
// to walk.
struct Comfort
{
    float bobbing = 1.0f;       // from 0 to 1, how much the head dips with every step
    float knees = 1.0f;         // the same for how far we go down after a jump
    float bumps = 1.0f;         // how much of uneven ground we feel at once
    float hands = 1.0f;         // how much they swing and lag behind
    float walkingSpeed = 5.0f;  // units per second
    float turning = 1.0f;       // how far the mouse turns us, compared to the usual
    float dot = 0.0f;           // from 0 to 1, how bright the dot in the middle of the picture is
    float edges = 0.0f;         // from 0 to 1, how dark the edges become while the view moves

    bool operator==(const Comfort&) const = default;

    engine::Gait gait() const;
};

// Remembers the settings from one run to the next, in a small text file where the desktop keeps such things.
class ComfortFile
{
public:
    explicit ComfortFile(Comfort& comfort);  // reads it
    ~ComfortFile();                          // writes it, if anything has changed
    ComfortFile(const ComfortFile&) = delete;
    ComfortFile& operator=(const ComfortFile&) = delete;

private:
    Comfort& comfort;
    Comfort before;
};

// The part of the menu that changes it. Where nobody can jump, the knees are left out.
void drawComfort(Comfort& comfort, bool canJump);

// Draws the dot and the dark edges over the finished picture.
class ComfortView
{
public:
    ComfortView();

    // Call once per frame, before the menu is drawn. "showDot" is off while it would be in the way.
    void draw(const Comfort& comfort, const engine::Camera& camera, bool showDot, double seconds, int width, int height);

    // The camera goes on in another room, where the same view has other numbers. That does not count as moving.
    void changeRoom();

private:
    engine::LookProgram programs;
    engine::EmptyVertices screen;
    glm::dmat3 lastTurning{1.0};  // of the camera
    glm::dvec3 lastPlace{0.0};
    bool roomChanged = false;
    float moving = 0.0f;  // from 0 to 1, follows how fast the view moves
    float dot = 0.0f;     // as bright as it is now
};
