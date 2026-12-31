#include "engine/objects/mold_hands.hpp"

#include <algorithm>
#include <vector>

namespace engine
{

// A stem of mold through some points of an arm. The w of a point is its thickness.
static StemPath stemThrough(const std::vector<glm::vec4>& corners, const glm::vec3& back, int number, int levels)
{
    StemPath path;
    path.levels = levels;
    path.stem = number;
    path.parentDirection = glm::vec3(0.0f);
    glm::vec3 side = back;
    float along = 0.0f;
    const int pieces = 4;
    const int last = static_cast<int>(corners.size()) - 1;
    const auto cornerAt = [&](int i)
    {
        return corners[static_cast<std::size_t>(std::clamp(i, 0, last))];
    };
    for (int i = 0; i < last; ++i)
    {
        const glm::vec4 a = cornerAt(i - 1);
        const glm::vec4 b = cornerAt(i);
        const glm::vec4 c = cornerAt(i + 1);
        const glm::vec4 d = cornerAt(i + 2);
        for (int k = i == 0 ? 0 : 1; k <= pieces; ++k)
        {
            // A smooth curve through all points, and its direction (Catmull-Rom).
            const float t = static_cast<float>(k) / static_cast<float>(pieces);
            const glm::vec4 place = 0.5f * (2.0f * b + t * (c - a) + t * t * (2.0f * a - 5.0f * b + 4.0f * c - d) +
                                            t * t * t * (3.0f * b - a - 3.0f * c + d));
            const glm::vec3 slope(0.5f * (c - a + 2.0f * t * (2.0f * a - 5.0f * b + 4.0f * c - d) +
                                          3.0f * t * t * (3.0f * b - a - 3.0f * c + d)));
            const glm::vec3 direction = glm::normalize(slope);
            side = glm::normalize(side - direction * glm::dot(side, direction));
            StemPoint point;
            point.center = moldHandScale * glm::vec3(place);
            point.side = side;
            point.other = glm::cross(direction, side);
            point.radius = 0.50f * moldHandScale * glm::mix(b.w, c.w, t);
            along += path.points.empty() ? 0.0f : glm::distance(path.points.back().center, point.center);
            point.along = along;
            path.points.push_back(point);
        }
    }
    return path;
}

void addMoldArm(const Arm& arm, bool left, Mold& mold)
{
    const int first = left ? 100 : 200;
    const glm::vec3 wrist(arm.wrist);
    const glm::vec3 toElbow = glm::vec3(arm.elbow) - wrist;
    std::vector<StemPath> stems;
    stems.push_back(stemThrough({arm.elbow, glm::mix(arm.elbow, arm.wrist, 0.5f), arm.wrist}, arm.back, first, 5));
    for (int i = 0; i < fingerCount; ++i)
    {
        // Every finger starts inside the forearm.
        const glm::vec4* joints = arm.joints + i * jointCount;
        const glm::vec3 beside = 0.45f * (glm::vec3(joints[0]) - wrist);
        std::vector<glm::vec4> corners = {glm::vec4(wrist + 0.22f * toElbow + 0.5f * beside, 0.7f * joints[0].w)};
        corners.insert(corners.end(), joints, joints + jointCount);
        stems.push_back(stemThrough(corners, arm.back, first + 1 + i, 6));

        // A berry on the fingertip, and small ones around it.
        const glm::vec3 tip(joints[jointCount - 1]);
        const glm::vec3 ahead = glm::normalize(tip - glm::vec3(joints[jointCount - 2]));
        const glm::vec3 across = glm::cross(ahead, arm.nails[i]);
        const float size = 1.25f * joints[jointCount - 1].w;
        const float shade = 0.13f + 0.17f * static_cast<float>(i);
        mold.berries.push_back({moldHandScale * (tip + size * ahead), moldHandScale * size, shade});
        mold.berries.push_back({moldHandScale * (tip - 0.6f * size * ahead + 1.05f * size * across),
                                0.50f * moldHandScale * size, shade + 0.31f});
        mold.berries.push_back({moldHandScale * (tip - 0.9f * size * ahead - 0.8f * size * across +
                                                 0.6f * size * arm.nails[i]),
                                0.38f * moldHandScale * size, shade + 0.05f});
    }
    weaveMold(stems, 0.32f, mold);
}

} // namespace engine
