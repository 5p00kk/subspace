#pragma once

#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/recorder.hpp"
#include "engine/core/screenshot.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/rendering/physarum_lab.hpp"

#include <string>

namespace engine
{

// Films a slime mold as it grows, without the room around it. Time goes by faster in there, and not at all while the mold
// is paused.
class MoldFilm
{
public:
    explicit MoldFilm(const std::string& folder);
    ~MoldFilm();
    MoldFilm(const MoldFilm&) = delete;
    MoldFilm& operator=(const MoldFilm&) = delete;

    void start(const Physarum& mold);
    void stop();
    bool isRunning() const;

    // Call once per frame, after the mold has grown. Leaves the window as the place to draw to.
    void update(const Physarum& mold, const MoldColor& color, double seconds);

    // The mold as it is now, in all of its detail. Leaves the window as the place to draw to.
    Picture photo(const Physarum& mold, const MoldColor& color);

    // How long the video is, or for some seconds what has become of it. Otherwise empty.
    std::string news() const;
    double length() const;  // of the video so far, in seconds
    std::string takeSaved();  // see Recorder

private:
    void paint(const Physarum& mold, const MoldColor& color, const glm::ivec2& size);

    Recorder recorder;
    LookProgram programs;
    EmptyVertices screen;
    GLuint framebuffer = 0;
    GLuint picture = 0;  // only while it is running
    int lastAge = 0;     // of the mold, in steps
    double wait = 0.0;   // seconds until there can be another picture
    std::string message;
    double messageAge = 0.0;  // seconds
};

} // namespace engine
