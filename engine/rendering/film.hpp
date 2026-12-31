#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

namespace engine
{

// Film grain and dark corners over the finished picture, for the ugly and jungle looks.
class Film
{
public:
    Film();
    ~Film();
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    void draw(Look look, int width, int height);

private:
    LookProgram programs;
    GLuint emptyVertexArray = 0;
};

} // namespace engine
