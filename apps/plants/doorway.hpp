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

// The dark between two rooms. The next one gets ready in there, so that nobody sees how long that takes.
class Doorway
{
public:
    void start()
    {
        stage = Stage::Entering;
        time = 0.0;
    }

    // Call once per frame. "ready" is whether the next room can be shown. Returns true once, when it is time to change to it.
    bool update(double seconds, bool ready)
    {
        time += std::min(seconds, 0.05);
        if (stage == Stage::Entering && time > timeToEnter)
        {
            stage = Stage::Inside;
            time = 0.0;
            return true;
        }
        if (stage == Stage::Inside && time > timeInside && (ready || time > longestTime))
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

    // Nothing is seen at all, and we are in the next room already.
    bool isInside() const
    {
        return stage == Stage::Inside;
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
    static constexpr double longestTime = 6.0;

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
