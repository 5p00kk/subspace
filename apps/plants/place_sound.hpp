#pragma once

#include "engine/core/look.hpp"
#include "engine/music/music.hpp"

// What a place sounds like: our steps on its ground, and its music.
engine::Ground groundOf(engine::Look look);
engine::Mood moodOf(engine::Look look);

// How loud that music is, from 0 to 1.
float musicShareOf(engine::Look look);
