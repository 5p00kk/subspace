#include "shared/draw_timer.hpp"

DrawTimer::DrawTimer()
{
    glGenQueries(2 * count, &queries[0][0]);
}

DrawTimer::~DrawTimer()
{
    glDeleteQueries(2 * count, &queries[0][0]);
}

void DrawTimer::start()
{
    // Read the oldest measurement before using its place again. By now it is ready.
    if (waiting[current])
    {
        GLuint64 before = 0;
        GLuint64 after = 0;
        glGetQueryObjectui64v(queries[current][0], GL_QUERY_RESULT, &before);
        glGetQueryObjectui64v(queries[current][1], GL_QUERY_RESULT, &after);
        sum += static_cast<double>(after - before) * 1e-6;
        ++frames;
        if (frames == 30)
        {
            shown = sum / frames;
            sum = 0.0;
            frames = 0;
        }
    }
    glQueryCounter(queries[current][0], GL_TIMESTAMP);
}

void DrawTimer::stop()
{
    glQueryCounter(queries[current][1], GL_TIMESTAMP);
    waiting[current] = true;
    current = (current + 1) % count;
}

double DrawTimer::milliseconds() const
{
    return shown;
}
