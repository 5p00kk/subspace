#include "vanishing.hpp"

using namespace engine;

void Vanishing::update(double seconds, bool wanted, Music& music, float volume, bool& shown)
{
    if (wanted == shown)
    {
        left = 0.0;
        return;
    }
    if (left <= 0.0)
    {
        music.playBeep(wanted, volume);
        left = Music::delay;
    }
    left -= seconds;
    if (left <= 0.0)
    {
        shown = wanted;
    }
}
