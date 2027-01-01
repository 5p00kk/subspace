#pragma once

#include "engine/engine.hpp"

// Listens to how we walk, and plays a step whenever a foot comes down. That is where the head is
// lowest, see Walker. As sound is late, each step is started ahead of time.
class Steps
{
public:
    void update(const engine::Motion& motion, double seconds, engine::Ground ground, engine::Music& music, float volume);

private:
    double lastStride = 0.0;
    double walked = 0.0;  // like the stride, but it never starts again at 0
    double steps = 0.0;
    float lastLanding = 0.0f;
};
