#pragma once

#include "engine/rendering/render_settings.hpp"
#include "shared/program.hpp"

// The looks this program offers: simple, pretty and ugly.
constexpr int looksShown = 3;

// Everything the control panel can change: how to draw, and how this program behaves.
struct Settings : engine::RenderSettings, CommonSettings
{
    bool fly = false;         // ignore gravity
    bool sweepMorph = false;  // move the shape of morphing space back and forth by itself
};
