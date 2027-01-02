#pragma once

#include "settings.hpp"

#include "engine/core/camera.hpp"
#include "engine/music/music.hpp"
#include "engine/objects/terminal.hpp"
#include "engine/rendering/renderer.hpp"

#include <glm/glm.hpp>

// The light in the lab. The cable of the computer leads into the dark, where the plant is mold, and the cord there leads back. On the way into
// the dark everything gets slower, and we hear that too.
class Lights
{
public:
    void pull(bool dark, engine::Renderer& renderer, engine::Music& music, float volume);

    bool isFailing() const;

    // Until the plug lies on the floor we cannot move, and look at it.
    bool holdsUs() const;

    void turnUs(engine::Camera& camera, const engine::Tree& terminal, double seconds);

    // How fast time goes by in the lab. 1 is as it should be.
    double pace() const;

    // Returns whether we are in the dark since just now.
    bool update(double seconds, Settings& settings, engine::RenderSettings& picture, engine::TerminalState& terminals, engine::Music& music, float volume);

private:
    // Seconds since the plug gave way.
    double sinceOut() const;

    // It comes along with our hand, and then it falls to the floor. In the computer's own frame, where -z is towards us.
    void movePlug(float seconds);

    double left = 0.0;  // seconds until the click is heard that turns the light on
    double cord = 0.0;  // units that it is pulled down
    double sinceStart = 0.0;
    bool starting = false;
    bool failing = false;
    bool isOut = false;      // the last lamp is off, but we are still in the lab
    double sincePull = 0.0;  // seconds since our hand went for the plug
    bool tugged = false;     // whether we were heard to
    bool heard = false;      // the same for when it came out
    glm::vec3 plug{0.0f};    // see TerminalState::unplugged
    glm::vec3 plugSpeed{0.0f};
    glm::dvec2 jolt{0.0};    // how far our view is off, in radians: left and up
    double quiet = 0.0;      // seconds of silence that are left
};
