#include "place_sound.hpp"

using namespace engine;

Ground groundOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Ground::Tiles;
    case Look::Glitch:
        return Ground::Grid;
    case Look::Jungle:
        return Ground::Moss;
    case Look::Moon:
        return Ground::Dust;
    case Look::Mountain:
        return Ground::Snow;
    case Look::Dark:
        return Ground::Soft;
    default:
        return Ground::Sand;
    }
}

Mood moodOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Mood::Room;
    case Look::Jungle:
        return Mood::Rainy;
    case Look::Moon:
        return Mood::Deep;
    case Look::Glitch:
        return Mood::Broken;
    case Look::Mountain:
        return Mood::Temple;
    case Look::Dark:
        return Mood::Gloomy;
    default:
        return Mood::Calm;
    }
}

// The moon is a quiet place, so its music stays farther away than that of the others.
float musicShareOf(Look look)
{
    return look == Look::Moon ? 0.6f : 1.0f;
}
