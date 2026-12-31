#include "engine/core/geometry.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace engine
{

// The hyperbolic replacement for the dot product: w counts negatively.
static double minkowski(const glm::dvec4& a, const glm::dvec4& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z - a.w * b.w;
}

double radiiPerUnit()
{
    // Width of a square whose corners measure 360/5 = 72 degrees instead of 90.
    static const double tileWidth =
        2.0 * std::acosh(std::cos(glm::pi<double>() / 5.0) / std::sin(glm::pi<double>() / 4.0));
    return tileWidth / tileSize;
}

float unitsPerRadius(Geometry geometry)
{
    return geometry == Geometry::Hyperbolic ? static_cast<float>(1.0 / radiiPerUnit()) : 1.0f;
}

glm::dmat4 translation(Geometry geometry, const glm::dvec3& step)
{
    if (geometry == Geometry::Flat)
    {
        return glm::translate(glm::dmat4(1.0), step);
    }

    const double length = glm::length(step);
    if (length == 0.0)
    {
        return glm::dmat4(1.0);
    }

    // A Lorentz boost: like a rotation, but mixing the direction of travel with w
    // through cosh and sinh instead of cos and sin.
    const glm::dvec3 direction = step / length;
    const double distance = length * radiiPerUnit();
    const double c = std::cosh(distance);
    const double s = std::sinh(distance);

    const glm::dmat3 linear =
        glm::dmat3(1.0) + (c - 1.0) * glm::outerProduct(direction, direction);
    glm::dmat4 result(linear);
    result[0].w = s * direction.x;
    result[1].w = s * direction.y;
    result[2].w = s * direction.z;
    result[3] = glm::dvec4(s * direction, c);
    return result;
}

glm::dmat4 placeOnFloor(Geometry geometry, const glm::dvec3& position)
{
    return translation(geometry, glm::dvec3(position.x, 0.0, position.z)) *
           translation(geometry, glm::dvec3(0.0, position.y, 0.0));
}

glm::dvec4 pointAt(Geometry geometry, const glm::dvec3& offset)
{
    // The last column of a movement is where it sends the origin.
    return translation(geometry, offset)[3];
}

glm::dvec3 offsetOf(Geometry geometry, const glm::dvec4& point)
{
    const glm::dvec3 xyz(point);
    const double length = glm::length(xyz);
    if (geometry == Geometry::Flat || length == 0.0)
    {
        return xyz;
    }
    return xyz / length * (std::asinh(length) / radiiPerUnit());
}

glm::dmat4 inverseMovement(Geometry geometry, const glm::dmat4& movement)
{
    if (geometry == Geometry::Flat)
    {
        const glm::dmat3 unrotate = glm::transpose(glm::dmat3(movement));
        glm::dmat4 result(unrotate);
        result[3] = glm::dvec4(-(unrotate * glm::dvec3(movement[3])), 1.0);
        return result;
    }

    // For Lorentz matrices: transpose, then flip the sign where space meets w.
    glm::dmat4 result = glm::transpose(movement);
    for (int i = 0; i < 3; ++i)
    {
        result[i].w = -result[i].w;
        result[3][i] = -result[3][i];
    }
    return result;
}

glm::dmat4 straighten(Geometry geometry, const glm::dmat4& movement)
{
    glm::dmat4 result = movement;

    if (geometry == Geometry::Flat)
    {
        const glm::dvec3 up = glm::normalize(glm::dvec3(movement[1]));
        const glm::dvec3 right = glm::normalize(glm::cross(up, glm::dvec3(movement[2])));
        result[0] = glm::dvec4(right, 0.0);
        result[1] = glm::dvec4(up, 0.0);
        result[2] = glm::dvec4(glm::cross(right, up), 0.0);
        return result;
    }

    // Gram-Schmidt with the Minkowski product. Position first: it is the one
    // column whose product with itself is -1, so its correction is added.
    result[3] /= std::sqrt(-minkowski(result[3], result[3]));
    for (int i = 0; i < 3; ++i)
    {
        result[i] += minkowski(result[i], result[3]) * result[3];
        for (int j = 0; j < i; ++j)
        {
            result[i] -= minkowski(result[i], result[j]) * result[j];
        }
        result[i] /= std::sqrt(minkowski(result[i], result[i]));
    }
    return result;
}

} // namespace engine
