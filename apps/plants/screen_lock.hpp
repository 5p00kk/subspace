#pragma once

#include "engine/core/camera.hpp"
#include "engine/objects/tree_model.hpp"

#include <glm/glm.hpp>

#include <optional>

// Someone who stands "outside", on the way to the screen of a computer: from 0 to 1, how "near" they are. There it fills this
// "share" of the height of our view, and we look right at it.
engine::Camera nearScreen(const engine::Camera& outside, const engine::Tree& terminal, double share, double aspect, double near);

// Takes us to the screen of a computer, and back to where we stood. In between our view rests on it, the keyboard belongs to the
// computer, and the mouse moves a pointer there.
class ScreenLock
{
public:
    void enter(const engine::Camera& camera, const engine::Tree& terminal);
    void leave();
    void drop();  // the same at once. We stay where we are, but not on our feet

    // Call once per frame, and do not move the camera besides as long as we are not free. "look" is how far the mouse turned us.
    void update(engine::Camera& camera, const glm::dvec2& look, double aspect, double seconds);

    bool isFree() const;
    bool isInside() const;  // or on the way in
    float share() const;    // from 0 to 1, how far we are on the way in

    // Whether the computer still is where it was, in the same space.
    bool fits(const engine::Camera& camera, const engine::Tree& terminal) const;

    // From (0, 0) at the upper left of the screen to (1, 1). There is none before the mouse moves, and after a key was used.
    std::optional<glm::vec2> pointer() const;
    void hidePointer();

private:
    engine::Camera outside{engine::Geometry::Flat, glm::dvec3(0.0), 0.0};
    engine::Tree computer;
    double part = 0.0;  // of the time that it takes
    bool inside = false;
    bool pointing = false;
    glm::dvec2 place{0.5};
};
