#pragma once

#include "engine/rendering/render_settings.hpp"

// The looks this program offers: simple, pretty and ugly.
constexpr int looksShown = 3;

// Everything the control panel can change: how to draw, and how this program behaves.
struct Settings : engine::RenderSettings
{
    bool fly = false;       // ignore gravity, except in tumbling space, where there is none
    bool flyAhead = false;  // keep moving straight ahead in tumbling space
    bool sweepMorph = false;  // move the shape of morphing space back and forth by itself

    bool fullscreen = false;

    bool music = true;
    float musicVolume = 0.6f;
};
