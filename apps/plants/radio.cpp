#include "radio.hpp"

#include "settings.hpp"

#include <algorithm>
#include <cctype>

using namespace engine;

// All places but the lab, which only has its fan, and then the dark. PhysarumLab::setRadio() has the letters for their names.
static const std::size_t stationCount = static_cast<std::size_t>(placeCount);
static_assert(labPlace == 0);

void Radio::switchOnOrOff()
{
    on = !on;
}

void Radio::switchOff()
{
    on = false;
}

void Radio::tune(int step)
{
    if (!on)
    {
        on = true;
        return;
    }
    number = (number + (step < 0 ? stationCount - 1 : 1)) % stationCount;
}

std::optional<Look> Radio::station() const
{
    if (!on)
    {
        return std::nullopt;
    }
    return number + 1 < stationCount ? placeLooks[number + 1] : Look::Dark;
}

std::string Radio::name() const
{
    std::string name = !on ? "" : number + 1 < stationCount ? placeNames[number + 1] : "Dark";
    name = name.substr(0, name.find('\''));  // "Ar-Rub' al-Khali" is too long for the display
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char letter) { return static_cast<char>(std::toupper(letter)); });
    return name;
}
