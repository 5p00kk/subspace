#include "engine/objects/curtain.hpp"

#include <cmath>

namespace engine
{

glm::vec3 eyeBefore(const Curtain& curtain, const Camera& camera)
{
    const Geometry geometry = camera.geometry();
    const glm::dmat4 place = placeOnFloor(geometry, glm::dvec3(curtain.position));
    const glm::dvec4 eye = inverseMovement(geometry, camera.view() * place) * glm::dvec4(0.0, 0.0, 0.0, 1.0);
    const glm::vec3 v = glm::vec3(glm::dvec3(eye) / eye.w) * unitsPerRadius(geometry);
    const float c = std::cos(curtain.yaw);
    const float s = std::sin(curtain.yaw);
    return {c * v.x - s * v.z, v.y, s * v.x + c * v.z};
}

Camera leavingCurtain(const Curtain& curtain, Geometry geometry, double distance)
{
    const glm::dvec3 facing(std::sin(static_cast<double>(curtain.yaw)), 0.0, std::cos(static_cast<double>(curtain.yaw)));
    Camera camera(geometry, glm::dvec3(curtain.position) + distance * facing, 0.0);
    camera.turn(std::atan2(-facing.x, -facing.z), 0.0);
    return camera;
}

} // namespace engine
