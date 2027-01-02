#include "gesture.hpp"

using namespace engine;

Magic Gesture::update(double seconds, bool leftDown, bool rightDown, Renderer& renderer, Music& music, float volume)
{
    left -= seconds;
    undecided -= seconds;
    if (left <= 0.0 && (leftDown || rightDown))
    {
        left = static_cast<double>(Hands::timeToClick);
        undecided = timeForBoth;
        leftHand = rightHand = false;
    }
    if (undecided > 0.0)
    {
        if (leftDown && !leftHand)
        {
            leftHand = true;
            renderer.snapFingers(true);
        }
        if (rightDown && !rightHand)
        {
            rightHand = true;
            renderer.snapFingers(false);
        }
        if (leftHand && rightHand)
        {
            undecided = 0.0;
        }
    }
    if (undecided > 0.0 || (!leftHand && !rightHand))
    {
        return Magic::None;
    }

    // The sound comes a little later than the decision.
    if (!decided)
    {
        decided = true;
        return leftHand && rightHand ? Magic::ChangeSpace : leftHand ? Magic::Grow : Magic::Vary;
    }
    if (left < Music::delay)
    {
        if (leftHand && !silent)
        {
            music.playSnap(volume);
        }
        if (rightHand && !silent)
        {
            music.playDeepSnap(volume);
        }
        leftHand = rightHand = decided = silent = false;
    }
    return Magic::None;
}

bool Gesture::isWaiting() const
{
    return left > 0.0;
}

void Gesture::beSilent()
{
    silent = true;
}

double Gesture::timeLeft() const
{
    return left;
}
