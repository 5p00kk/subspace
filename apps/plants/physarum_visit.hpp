#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "engine/rendering/renderer.hpp"
#include "doorway.hpp"
#include "physarum_computer.hpp"
#include "shared/full_view.hpp"
#include "steps.hpp"

#include <glm/glm.hpp>

#include <optional>

// The other lab, where a slime mold grows on a big screen. The plants stand still while we are here, and the
// mold does while we are not.
class PhysarumVisit
{
public:
    PhysarumVisit();

    void enter();             // through the door
    bool wantsToLeave() const;  // has gone through it

    struct Input
    {
        glm::dvec2 look{0.0};
        engine::Walker::Input steps;
        bool leftSnap = false;   // the fingers snapped: it starts to grow, or pauses
        bool rightSnap = false;  // it grows again from nothing
        bool lock = false;       // go to the big screen, or back
        bool held = false;       // we cannot move now, as a photo is taken
    };
    void update(const Input& input, double aspect, double seconds, engine::Renderer& renderer, engine::Music& music, float volume);
    void draw(engine::Renderer& renderer, int width, int height, bool hands = true);

    // Whether a photo should show the mold alone, because we look at it and it grows. And that photo.
    bool aimsAtMold() const;
    engine::Picture photoOfMold();
    PhotoNotes notes() const;

    const engine::Camera& view() const;
    bool watches() const;  // in the full view

    // Whether we look at the computer's screen, which is who gets the mouse button then.
    bool aims() const;
    void onMouseButton(bool down);

    void leave();  // finishes the film, if there is one
    void startOrStopFilm();
    std::optional<PhysarumComputer::Film> takeFilm();  // also call this while we are elsewhere

private:
    engine::Physarum mold{{64, 40}};
    PhysarumComputer computer{mold};  // chooses a better size
    engine::PhysarumLab room;
    engine::Camera camera;
    engine::Walker walker;
    FullView fullView;
    Steps footsteps;
    AutoDoor door;
    bool aiming = false;
    bool held = false;
    float darkness = 1.0f;  // on our hands, from 0 to 1
};
