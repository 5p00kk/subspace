#pragma once

#include "engine/music/music.hpp"
#include "engine/rendering/renderer.hpp"

// What a snap of the fingers does to the plant.
enum class Magic
{
    None,
    Grow,        // what the terminal says, exactly
    Vary,        // the same rules, but with some chance
    ChangeSpace  // flat or hyperbolic
};

// Snaps the fingers of the hand on the side of the mouse button, and says when that is heard and
// when it takes effect. Both buttons at almost the same time snap both hands, which is another
// thing to do.
class Gesture
{
public:
    // Returns what to do, once that is certain.
    Magic update(double seconds, bool leftDown, bool rightDown, engine::Renderer& renderer, engine::Music& music, float volume);

    bool isWaiting() const;

    // Something else makes the sound of this one.
    void beSilent();

    // Seconds until it is heard and takes effect.
    double timeLeft() const;

private:
    static constexpr double timeForBoth = 0.17;  // seconds in which the other button can follow

    double left = 0.0;  // seconds until it takes effect
    double undecided = 0.0;
    bool leftHand = false;  // these snap, and are not heard yet
    bool rightHand = false;
    bool decided = false;
    bool silent = false;
};
