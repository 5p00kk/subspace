#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "engine/rendering/renderer.hpp"
#include "doorway.hpp"
#include "physarum_computer.hpp"
#include "radio.hpp"
#include "screen_lock.hpp"
#include "shared/full_view.hpp"
#include "steps.hpp"
#include "visitor.hpp"

#include <glm/glm.hpp>

#include <optional>

// The other lab, where a slime mold grows on a big screen. The plants stand still while we are here, and the
// computer goes off once we are gone.
class PhysarumVisit
{
public:
    PhysarumVisit();

    void enter();  // by the menu
    void enter(const Visitor& visitor);  // on foot
    Visitor leave(const engine::DoorPlace& there) const;  // the same door in the corridor
    bool wantsToLeave() const;  // has gone through it

    struct Input
    {
        glm::dvec2 look{0.0};
        engine::Walker::Input steps;
        bool leftSnap = false;   // the fingers snapped: it starts to grow, or pauses
        bool rightSnap = false;  // it grows again from nothing
        bool lock = false;       // go to the screen that we look at, the big one or that of the computer
        bool unlock = false;     // and back
        int tune = 0;            // the radio, see Radio::tune()
        bool held = false;       // we cannot move now, as a photo is taken
    };
    void update(const Input& input, double aspect, double seconds, engine::Renderer& renderer, engine::Music& music, float volume);
    void draw(engine::Renderer& renderer, int width, int height, bool hands = true);  // over the corridor, if the door is open
    float doorOpen() const;  // from 0 to 1

    // While the door to the corridor is open and we are still out there, the mold grows too. "eye" is there, before the door
    // "there", and sees as much as is open.
    void updateFromOutside(double seconds);
    void drawFrom(const engine::Camera& eye, const engine::DoorPlace& there, float open, int width, int height);

    // Whether a photo should show the mold alone, because we look at it and it grows. And that photo.
    bool aimsAtMold() const;
    engine::Picture photoOfMold();
    PhotoNotes notes() const;

    const engine::Camera& view() const;
    bool watches() const;  // in the full view
    bool isLocked() const;      // to one of the screens
    bool usesKeyboard() const;  // to that of the computer
    void onKey(int key, int mods);

    // Whether we look at the computer's screen, which is who gets the mouse button then.
    bool aims() const;
    void onMouseButton(bool down);

    // The radio: whether we look at it, and whose music it plays. F switches it on or off. Nobody hears it out in the corridor.
    bool aimsAtRadio() const;
    std::optional<engine::Look> station() const;
    void switchRadioOff();

    void switchOff();  // when nobody can see it any more. It comes on again as we enter
    void stopFilm();  // finishes the film, if there is one
    void startOrStopFilm();
    std::optional<PhysarumComputer::Film> takeFilm();  // also call this while we are elsewhere

private:
    bool isOn() const;  // the computer has started

    engine::Physarum mold{{64, 40}};
    PhysarumComputer computer{mold};  // chooses a better size once it grows
    engine::PhysarumLab room;
    engine::Camera camera;
    engine::Walker walker;
    FullView fullView;
    ScreenLock screenLock;
    Steps footsteps;
    AutoDoor door;
    float power = 0.0f;  // of the computer, from 0 to 1
    bool aiming = false;
    Radio radio;
    bool onRadio = false;  // we look at it
    float radioGlow = 0.0f;
    bool held = false;
    float darkness = 1.0f;  // on our hands, from 0 to 1
};
