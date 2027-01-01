#pragma once

#include <vector>

namespace engine
{

// An old Zenit takes a photo: it is wound up, the mirror clacks up, and half a second later it falls down.
// Calculated once, as single values from -1 to 1 at the rate of MusicSynth.
std::vector<float> makeCameraSound();

// When the mirror gets there, in seconds.
constexpr float mirrorGoesUp = 0.449f;
constexpr float mirrorFalls = mirrorGoesUp + 0.5f;

} // namespace engine
