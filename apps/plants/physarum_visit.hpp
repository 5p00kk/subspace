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
        int zoom = 0;            // 1 to go to the big screen, -1 to go back, and 2 for whatever we did not do last
    };
    void update(const Input& input, double aspect, double seconds, engine::Renderer& renderer, engine::Music& music, float volume);
    void draw(engine::Renderer& renderer, int width, int height);

    // Whether we look at the computer's screen, which is who gets the mouse button then.
    bool aims() const;
    void onMouseButton(bool down);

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
    float darkness = 1.0f;  // on our hands, from 0 to 1
};
