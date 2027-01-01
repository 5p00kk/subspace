#pragma once

#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/camera.hpp"
#include "engine/core/look.hpp"
#include "engine/rendering/render_settings.hpp"

namespace engine
{

// Film grain and dark corners over the finished picture, for looks with hasFilm().
class Film
{
public:
    Film();
    ~Film();
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    void draw(Look look, int width, int height);

    // See RenderSettings::white and black. For all looks.
    void whiten(float white, float black, int width, int height);

    // While RenderSettings::warping is on: keeps the picture of the world, and later shows it as much
    // as it "remains". Before the hands are drawn, as they come along.
    void remain(const RenderSettings& settings, const Camera& camera, int width, int height);

    // The same time, but over everything.
    void warp(const RenderSettings& settings, int width, int height);

private:
    void makePictures(int width, int height);

    LookProgram programs;
    LookProgram whitePrograms;
    LookProgram warpPrograms;
    LookProgram remainPrograms;
    GLuint pictures[3] = {};  // the last one of the world, the one that remains, and one for the wave
    glm::dmat3 lastTurning{1.0};  // of the camera
    glm::dmat3 takenTurning{1.0};  // the same when the picture that remains was taken
    glm::dvec3 lastPlace{0.0};
    glm::dvec3 takenPlace{0.0};
    int pictureWidth = 0;
    int pictureHeight = 0;
    bool remained = false;
    EmptyVertices screen;
};

} // namespace engine
