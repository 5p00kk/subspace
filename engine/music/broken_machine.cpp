#include "engine/music/broken_machine.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

BrokenMachine::BrokenMachine(unsigned seed)
    : random(seed)
{
    for (std::vector<float>& ear : heard)
    {
        ear.assign(3 * sampleRate, 0.0f);
    }
}

float BrokenMachine::between(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

void BrokenMachine::startFault()
{
    const float pick = between(0.0f, 1.0f);
    faultSample = 0;
    if (pick < 0.50f)
    {
        fault = Fault::Stuck;
        pieceLength = static_cast<int>(between(0.07f, 0.19f) * sampleRate);
        pieces = static_cast<int>(between(3.0f, 6.9f));
    }
    else if (pick < 0.78f)
    {
        fault = Fault::Gaps;
        pieceLength = static_cast<int>(between(0.05f, 0.11f) * sampleRate);
        pieces = 2 * static_cast<int>(between(2.0f, 4.9f));
    }
    else
    {
        fault = Fault::Slow;
        pieceLength = static_cast<int>(between(0.9f, 1.5f) * sampleRate);
        pieces = 1;
    }
}

float BrokenMachine::playedBack(int ear, double lag) const
{
    const double size = static_cast<double>(heard[ear].size());
    const double place = std::fmod(static_cast<double>(position) - lag + size, size);
    const std::size_t index = static_cast<std::size_t>(place) % heard[ear].size();
    const float part = static_cast<float>(place - std::floor(place));
    return heard[ear][index] + part * (heard[ear][(index + 1) % heard[ear].size()] - heard[ear][index]);
}

void BrokenMachine::process(float& left, float& right)
{
    heard[0][position] = left;
    heard[1][position] = right;

    // Two slow waves that never line up make it wobble, like an old tape.
    const double wobble = 90.0 + 34.0 * std::sin(6.2832 * 0.43 * time) + 9.0 * std::sin(6.2832 * 3.1 * time);
    double lag = wobble;
    float wantedGate = 1.0f;
    if (fault == Fault::None && time >= nextFault)
    {
        startFault();
    }
    if (fault != Fault::None)
    {
        const int piece = faultSample / pieceLength;
        const int inPiece = faultSample % pieceLength;
        if (fault == Fault::Stuck)
        {
            // The same piece again and again, with soft ends.
            lag += static_cast<double>(piece * pieceLength);
            const int edge = std::min(inPiece, pieceLength - inPiece);
            wantedGate = piece > 0 && edge < 240 ? 0.0f : 1.0f;
        }
        else if (fault == Fault::Gaps)
        {
            wantedGate = piece % 2 == 0 ? 0.0f : 1.0f;
        }
        else
        {
            const double part = static_cast<double>(faultSample) / static_cast<double>(pieceLength);
            behind = 0.045 * sampleRate * std::pow(std::sin(3.14159265 * part), 2.0);
            lag += behind;
        }
        ++faultSample;
        if (faultSample >= pieces * pieceLength)
        {
            fault = Fault::None;
            nextFault = time + static_cast<double>(between(4.0f, 10.0f));
            gate = lag > 1000.0 ? 0.0f : gate;  // jumps back to now
        }
    }
    gate += 0.006f * (wantedGate - gate);

    // Few samples and few bits. What that adds at the top is taken away again, or it would hiss.
    if (++heldFor >= 6)
    {
        heldFor = 0;
        for (int ear = 0; ear < 2; ++ear)
        {
            const float value = std::tanh(7.0f * playedBack(ear, lag)) / 5.6f;
            const float levels = 64.0f;
            held[ear] = 0.45f * value + 0.55f * std::round(value * levels) / levels;
        }
    }
    float* ears[] = {&left, &right};
    for (int ear = 0; ear < 2; ++ear)
    {
        dull[ear][0] += 0.33f * (held[ear] - dull[ear][0]);
        dull[ear][1] += 0.33f * (dull[ear][0] - dull[ear][1]);
        *ears[ear] = gate * dull[ear][1];
    }
    position = (position + 1) % heard[0].size();
    time += 1.0 / sampleRate;
}

} // namespace engine
