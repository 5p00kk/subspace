#pragma once

// How much time to let pass in each frame. A screen shows all pictures equally long, but the moment at which we begin the next one
// wobbles a little. Moving by what was measured would make a steady walk look jerky, so this returns even steps, which still add up to
// the real time.
class FrameClock
{
public:
    explicit FrameClock(double now);

    // Call once per frame. In seconds, and never more than 0.1, so that nothing jumps after the program stalls.
    double step(double now);

private:
    double last;
    double period = 1.0 / 60.0;  // between two pictures of the screen, as far as we know
    double owed = 0.0;           // real time that has not been returned yet, or too much of it
};
