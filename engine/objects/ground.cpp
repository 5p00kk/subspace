#include "engine/objects/ground.hpp"

#include "engine/objects/moon.hpp"
#include "engine/objects/mountain.hpp"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstdint>

namespace engine
{

static const float mapReach = 48.0f;

// A random but fixed direction for each corner of the noise grid.
static glm::vec2 cornerDirection(int x, int z, unsigned seed)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(z) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    const float angle = glm::two_pi<float>() * static_cast<float>(h & 0xFFFFu) / 65536.0f;
    return {std::cos(angle), std::sin(angle)};
}

float perlin(float x, float z, unsigned seed)
{
    const float cellX = std::floor(x);
    const float cellZ = std::floor(z);
    const glm::vec2 part(x - cellX, z - cellZ);
    const auto corner = [&](int dx, int dz)
    {
        const glm::vec2 direction =
            cornerDirection(static_cast<int>(cellX) + dx, static_cast<int>(cellZ) + dz, seed);
        return glm::dot(direction, part - glm::vec2(dx, dz));
    };
    const glm::vec2 blend = part * part * part * (part * (part * 6.0f - 15.0f) + 10.0f);
    return glm::mix(glm::mix(corner(0, 0), corner(1, 0), blend.x),
                    glm::mix(corner(0, 1), corner(1, 1), blend.x), blend.y);
}

float groundHeight(float x, float z)
{
    // Wide dunes, longer across the wind than along it, with smaller swells on top.
    const float dunes = 1.05f * perlin(x / 13.0f + 3.7f, z / 8.5f + 1.3f, 5);
    const float swells = 0.24f * perlin(x / 4.6f, z / 3.9f, 9);
    const float toEdge = std::sqrt(x * x + z * z) / mapReach;
    return (dunes + swells) * (1.0f - glm::smoothstep(0.75f, 0.95f, toEdge));
}

GroundShape groundIn(Look look)
{
    if (look == Look::Moon)
    {
        return GroundShape(moonGround);
    }
    if (look == Look::Mountain)
    {
        return GroundShape(mountainGround);
    }
    return look == Look::Simple || look == Look::Glitch || isRoom(look) ? GroundShape() : GroundShape(groundHeight);
}

GroundMap makeGroundMap(Look look)
{
    const GroundShape heightAt = groundIn(look);
    GroundMap map;
    map.size = look == Look::Moon || look == Look::Mountain ? 384 : 768;  // those are only for the shadow of the plant
    map.reach = mapReach;
    const auto place = [&map](int index)
    {
        const float part = (static_cast<float>(index) + 0.5f) / static_cast<float>(map.size);
        return (2.0f * part - 1.0f) * map.reach;
    };
    const float step = 0.05f;
    for (int iz = 0; iz < map.size; ++iz)
    {
        for (int ix = 0; ix < map.size; ++ix)
        {
            const float x = place(ix);
            const float z = place(iz);
            map.cells.emplace_back(
                heightAt(x, z),
                (heightAt(x + step, z) - heightAt(x - step, z)) / (2.0f * step),
                (heightAt(x, z + step) - heightAt(x, z - step)) / (2.0f * step));
        }
    }
    return map;
}

} // namespace engine
