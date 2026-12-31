#include "engine/core/floor.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace engine
{

// A floor point in coordinates where straight lines look straight. In hyperbolic
// space that is the Klein model, which we project back onto the hyperboloid.
static glm::vec4 floorPoint(Geometry geometry, double x, double z)
{
    if (geometry == Geometry::Flat)
    {
        return glm::vec4(x, 0.0, z, 1.0);
    }
    return glm::vec4(glm::dvec4(x, 0.0, z, 1.0) / std::sqrt(1.0 - x * x - z * z));
}

static double halfTile(Geometry geometry)
{
    return (geometry == Geometry::Flat) ? tileSize / 2.0
                                        : std::tanh(tileSize / 2.0 * radiiPerUnit());
}

std::vector<Vertex> makeFloorTile(Geometry geometry, bool marked)
{
    const glm::vec3 cellColor(0.22f, 0.27f, 0.37f);
    const glm::vec3 borderColor(0.55f, 0.65f, 0.82f);
    const glm::vec3 xAxisColor(0.90f, 0.35f, 0.35f);
    const glm::vec3 zAxisColor(0.30f, 0.50f, 1.00f);

    const double half = halfTile(geometry);
    const int cells = static_cast<int>(tileSize);

    std::vector<Vertex> vertices;
    for (int i = 0; i <= cells; ++i)
    {
        const double offset = half * (2.0 * i / cells - 1.0);

        glm::vec3 alongX = cellColor;
        glm::vec3 alongZ = cellColor;
        if (i == 0 || i == cells)
        {
            alongX = alongZ = borderColor;
        }
        else if (marked && 2 * i == cells)
        {
            alongX = xAxisColor;
            alongZ = zAxisColor;
        }

        vertices.push_back({floorPoint(geometry, -half, offset), alongX});
        vertices.push_back({floorPoint(geometry, half, offset), alongX});
        vertices.push_back({floorPoint(geometry, offset, -half), alongZ});
        vertices.push_back({floorPoint(geometry, offset, half), alongZ});
    }
    return vertices;
}

std::vector<Vertex> makeSolidFloorTile(Geometry geometry)
{
    const double half = halfTile(geometry);
    const auto corner = [geometry, half](double x, double z)
    {
        const glm::vec3 onTile(x * tileSize / 2.0, z * tileSize / 2.0, 0.0);
        return Vertex{floorPoint(geometry, x * half, z * half), onTile};
    };

    // Many small squares, so that the shader can bend the tile into dunes.
    const int pieces = 20;
    std::vector<Vertex> vertices;
    for (int iz = 0; iz < pieces; ++iz)
    {
        for (int ix = 0; ix < pieces; ++ix)
        {
            const double left = 2.0 * ix / pieces - 1.0;
            const double right = 2.0 * (ix + 1) / pieces - 1.0;
            const double back = 2.0 * iz / pieces - 1.0;
            const double front = 2.0 * (iz + 1) / pieces - 1.0;
            const Vertex a = corner(left, front);
            const Vertex b = corner(right, front);
            const Vertex c = corner(right, back);
            const Vertex d = corner(left, back);
            vertices.insert(vertices.end(), {a, b, c, a, c, d});
        }
    }
    return vertices;
}

std::vector<glm::dmat4> placeFloorTiles(Geometry geometry, double radius)
{
    // From any tile, turn to face one of its four edges and step across it.
    // Nothing here says how many tiles meet at a corner: the space decides.
    glm::dmat4 stepAcross[4];
    for (int edge = 0; edge < 4; ++edge)
    {
        const glm::dmat4 turn = glm::rotate(glm::dmat4(1.0), edge * glm::half_pi<double>(),
                                            glm::dvec3(0.0, 1.0, 0.0));
        stepAcross[edge] = turn * translation(geometry, glm::dvec3(0.0, 0.0, -tileSize));
    }

    // Spread outwards from the origin. The list grows while we walk through it.
    std::vector<glm::dmat4> tiles = {glm::dmat4(1.0)};
    for (std::size_t i = 0; i < tiles.size(); ++i)
    {
        for (const glm::dmat4& step : stepAcross)
        {
            const glm::dmat4 next = straighten(geometry, tiles[i] * step);
            if (glm::length(offsetOf(geometry, next[3])) > radius)
            {
                continue;
            }

            const bool alreadyPlaced = std::any_of(tiles.begin(), tiles.end(),
                [&next](const glm::dmat4& tile)
                {
                    return glm::distance(tile[3], next[3]) < 1e-3;
                });
            if (!alreadyPlaced)
            {
                tiles.push_back(next);
            }
        }
    }
    return tiles;
}

} // namespace engine
