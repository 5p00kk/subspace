#pragma once

#include "engine/music/music.hpp"

// Makes the terminal vanish and come back, just when that is heard.
class Vanishing
{
public:
    void update(double seconds, bool wanted, engine::Music& music, float volume, bool& shown);

private:
    double left = 0.0;  // seconds until it is heard
};
