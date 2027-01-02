#pragma once

#include "engine/core/screenshot.hpp"
#include "engine/music/music.hpp"
#include "engine/rendering/renderer.hpp"

#include <functional>

// While a photo is taken: a hand covers the eyes, its fingers open and shut with the camera's mirror, and it
// goes away.
class Shoot
{
public:
    void start(engine::Renderer& renderer);

    // Returns whether that is still going on.
    bool update(double seconds, engine::Renderer& renderer, engine::Music& music, float volume);

private:
    enum class Stage
    {
        Idle,
        Raising,
        Aiming,
        Winding,  // the camera, which can be heard
        Looking,
        Shut,
        Lowering
    };
    Stage stage = Stage::Idle;
    double time = 0.0;  // seconds since it began
};

// A photo is sharp on a large screen too, however small the window is.
engine::Picture takePhoto(const std::function<void(int width, int height)>& draw, int width, int height);
