#pragma once

#include "engine/core/gl.hpp"

// Measures how long the graphics card works on a picture. The frame rate does not tell,
// because it includes waiting for the screen.
class DrawTimer
{
public:
    DrawTimer();
    ~DrawTimer();
    DrawTimer(const DrawTimer&) = delete;
    DrawTimer& operator=(const DrawTimer&) = delete;

    // Call before and after drawing.
    void start();
    void stop();

    // The average of the last half second or so, or 0 if there is none yet.
    double milliseconds() const;

private:
    // The card is a few frames behind, so several measurements are under way at once.
    static constexpr int count = 6;
    GLuint queries[count][2] = {};  // the time before and after
    bool waiting[count] = {};
    int current = 0;
    double sum = 0.0;
    int frames = 0;
    double shown = 0.0;
};
