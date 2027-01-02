#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/walker.hpp"
#include "doorway.hpp"
#include "steps.hpp"

// All that comes along when we walk from one room into the next, so that nobody notices.
struct Visitor
{
    engine::Camera camera;  // in the room that we come into
    engine::Walker walker;
    Steps footsteps;
    AutoDoor door;
};
