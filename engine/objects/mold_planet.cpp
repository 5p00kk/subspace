#include "engine/objects/mold_planet.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace engine
{

namespace
{

class PlanetBuilder
{
public:
    Mold build()
    {
        // The body. It hides everything on the far side.
        mold.berries.push_back({glm::vec3(0.0f), 0.975f, 0.0f});

        std::vector<StemPath> veins;
        for (int i = 0; i < 60; ++i)
        {
            veins.push_back(makeVein(i));
        }
        weaveMold(veins, 0.42f, mold);

        for (int i = 0; i < 1300; ++i)
        {
            addCreeper();
        }
        for (int i = 0; i < 120; ++i)
        {
            addColony();
        }
        for (int i = 0; i < 95; ++i)
        {
            addHanging();
        }
        return std::move(mold);
    }

private:
    float between(float low, float high)
    {
        return std::uniform_real_distribution<float>(low, high)(random);
    }

    // Anywhere on a ball of radius 1, equally likely.
    glm::vec3 somewhere()
    {
        const float y = between(-1.0f, 1.0f);
        const float angle = between(0.0f, glm::two_pi<float>());
        const float r = std::sqrt(1.0f - y * y);
        return {r * std::cos(angle), y, r * std::sin(angle)};
    }

    // Which way mold grows at a place on the ball. Neighbours agree, which makes streams and whirls.
    static glm::vec3 growthAt(const glm::vec3& place)
    {
        const glm::vec3 p = 2.3f * place;
        const glm::vec3 way(std::sin(1.9f * p.y + 0.6f) + 0.7f * std::cos(2.7f * p.z + 1.1f) + 0.35f * std::sin(6.1f * p.y),
                            std::sin(1.6f * p.z + 2.1f) + 0.7f * std::cos(2.3f * p.x + 4.0f) + 0.35f * std::sin(5.3f * p.z),
                            std::sin(2.1f * p.x + 3.7f) + 0.7f * std::cos(1.8f * p.y + 0.2f) + 0.35f * std::sin(5.7f * p.x));
        const glm::vec3 along = way - place * glm::dot(way, place);
        return along / std::max(glm::length(along), 1e-3f);
    }

    // A thick strand, woven like the stems of the plants.
    StemPath makeVein(int number)
    {
        StemPath path;
        path.stem = number;
        path.parentDirection = glm::vec3(0.0f);
        glm::vec3 place = somewhere();
        const float radius = between(0.030f, 0.085f);
        const int count = 34;
        const float step = between(0.030f, 0.055f);
        for (int i = 0; i < count; ++i)
        {
            const glm::vec3 growth = growthAt(place);
            const float part = static_cast<float>(i) / static_cast<float>(count - 1);
            StemPoint point;
            point.center = (1.0f + 0.5f * radius) * place;
            point.side = place;
            point.other = glm::cross(growth, place);
            point.radius = radius * (1.0f - 0.7f * part);
            point.along = step * static_cast<float>(i);
            path.points.push_back(point);
            place = glm::normalize(place + step * growth);
        }
        return path;
    }

    // A single thread that creeps over the ground.
    void addCreeper()
    {
        glm::vec3 place = somewhere();
        const float thick = std::pow(between(0.0f, 1.0f), 5.0f);
        const float radius = 0.0038f + 0.0210f * thick;
        const float glow = between(0.10f, 0.30f) + 0.40f * thick;
        const float stray = between(-0.7f, 0.7f);
        const float shift = between(0.0f, 6.0f);
        const int count = std::uniform_int_distribution<int>(18, 60)(random);
        std::vector<ThreadPoint> points;
        for (int i = 0; i < count; ++i)
        {
            const float way = static_cast<float>(i);
            const float height = 0.985f + 0.022f * (1.0f + std::sin(0.55f * way + shift));
            points.push_back({height * place, radius, glow * (1.0f + 0.3f * std::sin(0.8f * way + 2.0f * shift))});
            const glm::vec3 growth = growthAt(place);
            const glm::vec3 aside = glm::cross(place, growth);
            place = glm::normalize(place + 0.026f * (growth + (stray + 0.6f * std::sin(0.31f * way + shift)) * aside));
        }
        addThread(points);
    }

    // A crowd of berries on short stalks.
    void addColony()
    {
        const glm::vec3 middle = somewhere();
        const float wide = between(0.05f, 0.17f);
        const int count = std::uniform_int_distribution<int>(8, 40)(random);
        for (int i = 0; i < count; ++i)
        {
            const glm::vec3 foot = glm::normalize(middle + wide * std::sqrt(between(0.0f, 1.0f)) * somewhere());
            const float size = glm::mix(0.007f, 0.032f, std::pow(between(0.0f, 1.0f), 2.6f));
            const glm::vec3 berry = foot * (1.0f + size + between(0.002f, 0.030f));
            mold.berries.push_back({berry, size, between(0.0f, 1.0f)});
            addThread({{0.98f * foot, 0.0050f, 0.45f}, {glm::mix(foot, berry, 0.5f) + 0.006f * somewhere(), 0.0036f, 0.45f},
                       {berry, 0.0040f, 0.5f}});
        }
    }

    // A loose thread that lets go of the ground and hangs down into space.
    void addHanging()
    {
        glm::vec3 place = somewhere();
        place = glm::normalize(glm::vec3(place.x, -0.15f - 0.75f * std::abs(place.y), place.z));
        const float length = 0.10f + 0.95f * std::pow(between(0.0f, 1.0f), 2.5f);
        const glm::vec3 outwards = 0.10f * length * glm::vec3(place.x, 0.0f, place.z);
        const float shift = between(0.0f, 6.0f);
        const float radius = between(0.0038f, 0.0085f);
        const int count = 16;
        std::vector<ThreadPoint> points;
        for (int i = 0; i <= count; ++i)
        {
            const float part = static_cast<float>(i) / static_cast<float>(count);
            const glm::vec3 sway = 0.020f * part * glm::vec3(std::sin(7.0f * part + shift), 0.0f, std::cos(6.0f * part + 2.0f * shift));
            points.push_back({place + std::sqrt(part) * outwards - glm::vec3(0.0f, length * part, 0.0f) + sway,
                              radius * (1.0f - 0.5f * part), 0.38f * (1.0f - 0.35f * part)});
        }
        if (between(0.0f, 1.0f) < 0.65f)
        {
            const float size = between(0.008f, 0.019f);
            mold.berries.push_back({points.back().position - glm::vec3(0.0f, size, 0.0f), size, between(0.0f, 1.0f)});
        }
        addThread(points);
    }

    // The first and last point are there twice, the second time without a width, see thread.vert.
    void addThread(std::vector<ThreadPoint> points)
    {
        points.front().along = between(0.0f, 37.0f);  // no two look alike
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            points[i].along = points[i - 1].along + glm::distance(points[i - 1].position, points[i].position);
        }
        ThreadPoint first = points.front();
        ThreadPoint last = points.back();
        first.radius = last.radius = -1.0f;
        mold.threads.push_back(first);
        mold.threads.insert(mold.threads.end(), points.begin(), points.end());
        mold.threads.push_back(last);
    }

    std::mt19937 random{8};
    Mold mold;
};

} // namespace

Mold makeMoldPlanet()
{
    return PlanetBuilder().build();
}

} // namespace engine
