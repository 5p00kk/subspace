#pragma once

#include "engine/core/look.hpp"

#include <cstddef>
#include <optional>
#include <string>

// A small radio that plays the music of other places. It is off at first.
class Radio
{
public:
    void switchOnOrOff();
    void switchOff();

    // To another station, 1 for the next one and -1 for the one before. Switches it on if it is off, where it was.
    void tune(int step);

    std::optional<engine::Look> station() const;  // whose music it plays, if it is on
    std::string name() const;                     // of that place in capital letters, or empty while it is off

private:
    bool on = false;
    std::size_t number = 0;
};
