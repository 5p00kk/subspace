#pragma once

#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

namespace engine
{

// Film grain and dark corners over the finished picture, for looks with hasFilm().
class Film
{
public:
    Film();

    void draw(Look look, int width, int height);

private:
    LookProgram programs;
    EmptyVertices screen;
};

} // namespace engine
