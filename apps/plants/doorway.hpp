#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

// A door that opens by itself as long as someone is near.
class AutoDoor
{
public:
    void update(bool someoneNear, double seconds)
    {
        part = std::clamp(part + static_cast<float>(seconds) * (someoneNear ? 1.6f : -1.2f), 0.0f, 1.0f);
    }

    float open() const  // from 0 to 1
    {
        return glm::smoothstep(0.0f, 1.0f, part);
    }

private:
    float part = 0.0f;
};

// The dark between two rooms, when the menu takes us there.
class Doorway
{
public:
    void start()
    {
        stage = Stage::Entering;
        time = 0.0;
    }

    // Call once per frame. Returns true once, when it is time to change to the next room.
    bool update(double seconds)
    {
        time += std::min(seconds, 0.05);
        if (stage == Stage::Entering && time > timeToEnter)
        {
            stage = Stage::Inside;
            time = 0.0;
            return true;
        }
        if (stage == Stage::Inside && time > timeInside)
        {
            stage = Stage::Leaving;
            time = 0.0;
        }
        else if (stage == Stage::Leaving && time > timeToLeave)
        {
            stage = Stage::Away;
        }
        return false;
    }

    bool isUnderWay() const
    {
        return stage != Stage::Away;
    }

    float black() const  // from 0 to 1
    {
        const double part = stage == Stage::Entering ? time / timeToEnter : stage == Stage::Leaving ? 1.0 - time / timeToLeave : stage == Stage::Inside ? 1.0 : 0.0;
        return static_cast<float>(glm::smoothstep(0.0, 1.0, part));
    }

private:
    // Seconds.
    static constexpr double timeToEnter = 0.30;
    static constexpr double timeInside = 0.20;
    static constexpr double timeToLeave = 0.60;

    enum class Stage
    {
        Away,
        Entering,
        Inside,
        Leaving
    };
    Stage stage = Stage::Away;
    double time = 0.0;  // since it began
};
