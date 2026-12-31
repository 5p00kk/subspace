#include "engine/objects/mold.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <unordered_map>

namespace engine
{

namespace
{

const std::size_t mostThreadPoints = 500'000;
const int stepsPerLevel = 5;  // points of a thread from knot to knot
const std::size_t mostHanging = 600;
const std::size_t mostLinks = 4'000;

// A fixed random number from 0 to 1 for a pair of numbers.
float chance(int a, int b)
{
    std::uint32_t h = static_cast<std::uint32_t>(a) * 374761393u + static_cast<std::uint32_t>(b) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / static_cast<float>(0x1000000);
}

// Wanders smoothly between -1 and 1.
float wander(int number, float place)
{
    const float cell = std::floor(place);
    const float part = place - cell;
    const float smooth = part * part * (3.0f - 2.0f * part);
    const int i = static_cast<int>(cell);
    return 2.0f * glm::mix(chance(number, i), chance(number, i + 1), smooth) - 1.0f;
}

class MoldBuilder
{
public:
    MoldBuilder(const std::vector<StemPath>& stems, const std::vector<BerryPlace>& leaves, Mold& target)
        : paths(stems),
          places(leaves),
          model(target)
    {
    }

    void build()
    {
        joinPieces();

        // Big plants get fewer threads on each stem, so that they can still be drawn.
        float wanted = 1.0f;
        for (const Stem& stem : stems)
        {
            const float radius = stem.points.front().radius;
            const float levels = lengthOf(stem) / levelHeight(radius) + 1.0f;
            wanted += levels * static_cast<float>(2 * stepsPerLevel) *
                      static_cast<float>(threadsOn(radius) + 2 * fineThreadsOn(radius));
        }
        fewer = std::min(1.0f, 0.72f * static_cast<float>(mostThreadPoints) / wanted);

        for (const Stem& stem : stems)
        {
            weave(stem, false);
            weave(stem, true);
            addAir(stem);
        }
        addBerries();
        addLinks();
        addHanging();
        addRoots();
    }

    void onlyWeave(float detail)
    {
        joinPieces();
        fewer = detail;
        for (const Stem& stem : stems)
        {
            weave(stem, false);
            weave(stem, true);
        }
    }

private:
    // Stems that go on over several pieces become one stem again. Parents come first.
    void joinPieces()
    {
        for (const StemPath& path : paths)
        {
            const auto known = stemNumbers.find(path.stem);
            if (known == stemNumbers.end())
            {
                stemNumbers.emplace(path.stem, stems.size());
                stems.push_back({path.points, path.parentDirection, path.parentRadius, path.stem, path.levels});
                continue;
            }
            std::vector<StemPoint>& points = stems[known->second].points;
            points.insert(points.end(), path.points.begin() + 1, path.points.end());
        }
    }

    struct Stem
    {
        std::vector<StemPoint> points;
        glm::vec3 parentDirection;
        float parentRadius;
        int number;
        int levels;
    };

    static float lengthOf(const Stem& stem)
    {
        return stem.points.back().along - stem.points.front().along;
    }

    int threadsOn(float radius) const
    {
        return std::max(2, static_cast<int>(std::lround(fewer * std::min(3.0f + 360.0f * radius, 30.0f))));
    }

    int fineThreadsOn(float radius) const
    {
        return static_cast<int>(std::lround(fewer * std::min(1.0f + 420.0f * radius, 30.0f)));
    }

    // The weave is wider than a solid stem would be.
    static float shellOf(float radius)
    {
        return 0.004f + 1.45f * radius;
    }

    static float levelHeight(float radius)
    {
        return 0.030f + 1.55f * radius;
    }

    static StemPoint pointAt(const Stem& stem, float along)
    {
        const std::vector<StemPoint>& points = stem.points;
        const auto after = std::lower_bound(points.begin(), points.end(), along, [](const StemPoint& point, float wanted)
        {
            return point.along < wanted;
        });
        if (after == points.begin())
        {
            return points.front();
        }
        if (after == points.end())
        {
            return points.back();
        }
        const StemPoint& a = *(after - 1);
        const StemPoint& b = *after;
        const float part = (along - a.along) / std::max(b.along - a.along, 1e-6f);
        return {glm::mix(a.center, b.center, part), glm::normalize(glm::mix(a.side, b.side, part)),
                glm::normalize(glm::mix(a.other, b.other, part)), glm::mix(a.radius, b.radius, part), along};
    }

    // A hollow weave around a stem. Around it are knots, in levels one above the other. Every
    // thread goes from knot to knot, one to the left or right at a time, so threads cross,
    // melt together where they share a knot, and part again. The fine weave has more knots, and
    // fills the gaps from inside.
    void weave(const Stem& stem, bool fine)
    {
        const float firstRadius = stem.points.front().radius;
        const float start = stem.points.front().along;
        const float length = lengthOf(stem);
        const float height = levelHeight(firstRadius) * (fine ? 0.55f : 1.0f);
        const int levels = stem.levels > 0 ? stem.levels * (fine ? 3 : 2) / 2
                                           : std::max(2, static_cast<int>(std::lround(length / height)));
        const int knots = fine ? 11 : (firstRadius > 0.02f ? 7 : 5);
        const int count = fine ? fineThreadsOn(firstRadius) : threadsOn(firstRadius);
        const int base = stem.number * 97 + (fine ? 50'021 : 0);

        for (int k = 0; k < count; ++k)
        {
            const int number = base + 1013 * k;
            const float thick = chance(number, 4);
            const int hand = k % 2 == 0 ? 1 : -1;  // half of them wind to the left
            int knot = k % knots;
            std::vector<int> way{knot};
            for (int level = 0; level < levels; ++level)
            {
                const float luck = chance(number, 100 + level);
                const int step = luck < 0.52f ? hand : (luck < 0.80f ? 0 : (luck < 0.93f ? -hand : 2 * hand));
                knot += step;
                way.push_back(knot);
            }

            std::vector<ThreadPoint> thread;
            for (int level = 0; level < levels; ++level)
            {
                const int steps = level + 1 == levels ? stepsPerLevel : stepsPerLevel - 1;
                for (int i = 0; i <= steps; ++i)
                {
                    const float part = static_cast<float>(i) / static_cast<float>(stepsPerLevel);
                    const float smooth = part * part * (3.0f - 2.0f * part);
                    const Knot from = knotAt(base, level, way[static_cast<std::size_t>(level)], knots);
                    const Knot to = knotAt(base, level + 1, way[static_cast<std::size_t>(level) + 1], knots);
                    const float place = std::clamp((static_cast<float>(level) + part + glm::mix(from.higher, to.higher, smooth)) /
                                                       static_cast<float>(levels), 0.0f, 1.0f);
                    const StemPoint point = pointAt(stem, start + place * length);

                    // Not all threads reach the thin end. They stop at a knot.
                    const float wantedHere = static_cast<float>(count) * shellOf(point.radius) / shellOf(firstRadius);
                    if (i == 0 && level > 1 && static_cast<float>(k) > wantedHere + 1.0f)
                    {
                        level = levels;
                        break;
                    }

                    // Between knots it passes over or under the others.
                    const float between = std::sin(glm::pi<float>() * part);
                    const float over = ((level + k) % 2 == 0 ? 0.20f : -0.24f) * between;
                    const float angle = glm::mix(from.angle, to.angle, smooth) +
                                        0.10f * between * wander(number, 2.0f * static_cast<float>(level) + part);
                    const float shell = shellOf(point.radius) * (glm::mix(from.out, to.out, smooth) + over) * (fine ? 0.80f : 1.0f);
                    glm::vec3 position = point.center + shell * (std::cos(angle) * point.side + std::sin(angle) * point.other);

                    // A branch begins further down, in the weave of the stem that it leaves.
                    const float gone = place * length / std::max(4.0f * stem.parentRadius, 0.02f);
                    const float back = stem.parentRadius * (0.8f + 3.2f * chance(number, 5)) * std::exp(-2.2f * gone);
                    position -= back * stem.parentDirection;

                    // Thicker at the knots, where it melts into the others.
                    const float flare = 1.0f + (fine ? 0.5f : 0.75f) * std::pow(1.0f - between, 2.0f);
                    ThreadPoint out;
                    out.position = position;
                    out.radius = fine ? 0.0006f + 0.020f * shell + 0.0016f * thick * thick
                                      : 0.0009f + shell * (0.040f + 0.115f * thick * thick * thick);
                    out.radius *= flare * (1.0f + 0.18f * wander(number + 13, 14.0f * point.along));
                    out.glow = fine ? 0.22f + 0.16f * thick
                                    : 0.30f + 0.36f * thick + 0.14f * wander(number + 17, 4.0f * point.along);
                    out.glow *= 1.0f + 1.9f * over;  // darker where it passes under others
                    thread.push_back(out);
                }
            }
            // Both ends get thin, so that none looks cut off.
            for (std::size_t i = 0; i < thread.size(); ++i)
            {
                const std::size_t toEnd = std::min(i, thread.size() - 1 - i);
                thread[i].radius *= std::min(1.0f, 0.12f + 0.22f * static_cast<float>(toEnd));
            }
            // Rounding off the corners of thin threads would hardly show here.
            addThread(thread, !fine && shellOf(firstRadius) > 0.025f);
        }
    }

    struct Knot
    {
        float angle;
        float higher;  // than its level, in levels
        float out;     // compared to the shell
    };

    // "which" may count further than once around, so that angles do not jump.
    static Knot knotAt(int base, int level, int which, int knots)
    {
        const int same = ((which % knots) + knots) % knots;
        const int number = base + 7919 * level + 31 * same;
        const float turn = glm::two_pi<float>() / static_cast<float>(knots);
        return {turn * (static_cast<float>(which) + 0.5f * static_cast<float>(level % 2) + 0.55f * (chance(number, 61) - 0.5f)),
                0.55f * (chance(number, 62) - 0.5f), glm::mix(0.82f, 1.16f, chance(number, 63))};
    }

    // A wide, faint thread along thick stems is the glow in the air.
    void addAir(const Stem& stem)
    {
        std::vector<ThreadPoint> thread;
        for (std::size_t i = 0; i < stem.points.size(); ++i)
        {
            const StemPoint& point = stem.points[i];
            const float ends = std::min({1.0f, 0.34f * static_cast<float>(i), 0.34f * static_cast<float>(stem.points.size() - 1 - i)});
            const float strong = ends * glm::smoothstep(0.006f, 0.016f, point.radius);
            thread.push_back({point.center, 0.09f + 4.5f * point.radius, -0.0001f - 0.16f * strong});
        }
        if (stem.points.front().radius > 0.010f)
        {
            addThread(thread);
        }
    }

    // Threads follow each other in one list. The first and last point of each are there twice,
    // the second time without a width, see thread.vert.
    void addThread(const std::vector<ThreadPoint>& corners, bool rounded = true)
    {
        // A curve through all corners, with one more point between each two.
        std::vector<ThreadPoint> points;
        for (std::size_t i = 0; i < corners.size(); ++i)
        {
            points.push_back(corners[i]);
            if (rounded && i + 1 < corners.size())
            {
                const ThreadPoint& a = corners[i > 0 ? i - 1 : 0];
                const ThreadPoint& b = corners[i];
                const ThreadPoint& c = corners[i + 1];
                const ThreadPoint& d = corners[std::min(i + 2, corners.size() - 1)];
                points.push_back({0.5625f * (b.position + c.position) - 0.0625f * (a.position + d.position),
                                  0.5f * (b.radius + c.radius), 0.5f * (b.glow + c.glow)});
            }
        }
        if (points.size() < 2 || model.threads.size() + points.size() + 2 > mostThreadPoints)
        {
            return;
        }
        points.front().along = 37.0f * chance(static_cast<int>(model.threads.size()), 3);  // no two look alike
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            points[i].along = points[i - 1].along + glm::distance(points[i - 1].position, points[i].position);
        }
        ThreadPoint first = points.front();
        ThreadPoint last = points.back();
        first.radius = -1.0f;
        last.radius = -1.0f;
        model.threads.push_back(first);
        model.threads.insert(model.threads.end(), points.begin(), points.end());
        model.threads.push_back(last);
    }

    void addBerries()
    {
        int number = 0;
        for (const BerryPlace& place : places)
        {
            ++number;
            const float size = place.length * glm::mix(0.10f, 0.30f, std::pow(chance(number, 31), 2.2f));
            const glm::vec3 middle = place.stem + place.direction * (0.35f * place.length + size) +
                                     0.12f * place.length * scatter(number, 32);
            model.berries.push_back({middle, size, chance(number, 35)});

            // Often a small one sits next to it.
            if (chance(number, 36) < 0.45f)
            {
                const float small = size * glm::mix(0.35f, 0.65f, chance(number, 37));
                const glm::vec3 beside = glm::normalize(scatter(number, 38) + 0.01f);
                model.berries.push_back({middle + 0.95f * (size + small) * beside, small, chance(number, 41)});
            }

            const glm::vec3 half = glm::mix(place.stem, middle, 0.5f) + 0.10f * place.length * scatter(number, 42);
            addThread({{place.stem, 0.0035f, 0.7f}, {half, 0.0022f, 0.6f}, {middle, 0.0030f, 0.7f}});
        }
    }

    static glm::vec3 scatter(int number, int which)
    {
        return 2.0f * glm::vec3(chance(number, which), chance(number, which + 1), chance(number, which + 2)) - 1.0f;
    }

    // Loose threads from one stem to another close by, which make it a network.
    void addLinks()
    {
        const float reach = 0.42f;
        const auto cellOf = [reach](const glm::vec3& place)
        {
            return glm::ivec3(glm::floor(place / reach));
        };
        const auto keyOf = [](const glm::ivec3& cell)
        {
            return (static_cast<std::int64_t>(cell.x + 4096) << 40) | (static_cast<std::int64_t>(cell.y + 4096) << 20) |
                   static_cast<std::int64_t>(cell.z + 4096);
        };
        std::unordered_map<std::int64_t, std::vector<std::size_t>> cells;
        for (std::size_t i = 0; i < paths.size(); ++i)
        {
            cells[keyOf(cellOf(paths[i].points.back().center))].push_back(i);
        }

        std::mt19937 random(5);
        std::uniform_real_distribution<float> part(0.0f, 1.0f);
        const std::size_t tries = std::min(12 * paths.size(), 5 * mostLinks);
        std::size_t made = 0;
        for (std::size_t n = 0; n < tries && made < std::min(mostLinks, paths.size()); ++n)
        {
            const StemPath& from = paths[random() % paths.size()];
            const StemPoint& a = from.points[random() % from.points.size()];
            const glm::ivec3 step(static_cast<int>(random() % 3) - 1, static_cast<int>(random() % 3) - 1,
                                  static_cast<int>(random() % 3) - 1);
            const auto found = cells.find(keyOf(cellOf(a.center) + step));
            if (found == cells.end())
            {
                continue;
            }
            const StemPath& to = paths[found->second[random() % found->second.size()]];
            const StemPoint& b = to.points[random() % to.points.size()];
            const float distance = glm::distance(a.center, b.center);
            if (to.stem == from.stem || distance < 0.06f || distance > 1.6f * reach)
            {
                continue;
            }
            ++made;

            // It leaves along one stem and arrives along the other.
            const glm::vec3 leaving = glm::normalize(from.points.back().center - from.points.front().center + 1e-5f);
            const glm::vec3 arriving = glm::normalize(to.points.back().center - to.points.front().center + 1e-5f);
            const glm::vec3 c = a.center + distance * (0.1f + 0.5f * part(random)) * leaving;
            const glm::vec3 d = b.center - distance * (0.1f + 0.5f * part(random)) * arriving;
            const float thick = 0.0005f + 0.0032f * std::pow(part(random), 7.0f);
            const float glow = 0.12f + 0.55f * std::pow(part(random), 2.0f);
            const float sag = distance * (0.15f + 0.75f * part(random));  // it hangs down in the middle
            const int number = static_cast<int>(n);
            const int pieces = std::clamp(static_cast<int>(distance / 0.030f), 8, 20);
            std::vector<ThreadPoint> thread;
            for (int i = 0; i <= pieces; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(pieces);
                const float s = 1.0f - t;
                glm::vec3 place = s * s * s * a.center + 3.0f * s * s * t * c + 3.0f * s * t * t * d + t * t * t * b.center;
                place.y = std::max(place.y - sag * 4.0f * s * t, 0.02f);
                place += 0.05f * distance * 4.0f * s * t *
                         glm::vec3(wander(number, 3.0f * t), wander(number + 1, 3.0f * t), wander(number + 2, 3.0f * t));
                const float wide = 1.0f + 4.0f * std::pow(std::abs(2.0f * t - 1.0f), 4.0f);  // flared at both ends
                thread.push_back({place, thick * wide, glow});
            }
            addThread(thread, false);
        }
    }

    // Threads that hang down from the branches with a loose end, some with a small berry on it.
    void addHanging()
    {
        std::mt19937 random(8);
        std::uniform_real_distribution<float> part(0.0f, 1.0f);
        const std::size_t count = std::min(mostHanging, paths.size() / 7 + 60);
        for (std::size_t n = 0; n < count; ++n)
        {
            const StemPath& path = paths[random() % paths.size()];
            const StemPoint& from = path.points[random() % path.points.size()];
            const float wanted = 0.15f + 1.35f * std::pow(part(random), 2.2f);
            const float length = std::min(wanted, 0.92f * from.center.y);
            const float thick = 0.0006f + 0.0016f * std::pow(part(random), 5.0f);
            const float glow = 0.22f + 0.45f * part(random);
            const float turn = glm::two_pi<float>() * part(random);
            const bool berry = part(random) < 0.30f;
            const float size = 0.007f + 0.013f * part(random);
            const float shade = part(random);
            if (from.center.y < 0.5f || length < 0.12f)
            {
                continue;
            }

            // It leaves the weave sideways, and soon points straight down.
            const glm::vec3 outwards(std::cos(turn), 0.0f, std::sin(turn));
            const float aside = shellOf(from.radius) + 0.03f * part(random);
            const int number = static_cast<int>(n) + 40'000;
            const int pieces = std::clamp(static_cast<int>(length / 0.06f), 6, 22);
            std::vector<ThreadPoint> thread;
            for (int i = 0; i <= pieces; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(pieces);
                const float down = length * t;
                glm::vec3 place = from.center + outwards * aside * (1.0f - std::exp(-down / 0.03f));
                place.y -= down;
                place += 0.022f * t * glm::vec3(wander(number, 5.0f * down), 0.0f, wander(number + 1, 5.0f * down));
                thread.push_back({place, thick * (1.0f + 2.5f * std::exp(-down / 0.03f)), glow});
            }
            const glm::vec3 tip = thread.back().position;
            addThread(thread, false);
            if (berry)
            {
                model.berries.push_back({tip - glm::vec3(0.0f, 0.8f * size, 0.0f), size, shade});
            }
        }
    }

    // Threads that creep over the ground.
    void addRoots()
    {
        const StemPoint& foot = paths.front().points.front();
        const float ground = 0.088f;  // plants stand a little deeper than the ground
        for (int number = 0; number < 90; ++number)
        {
            float heading = glm::two_pi<float>() * chance(number, 51);
            const float length = 0.25f + 1.6f * std::pow(chance(number, 52), 2.0f);
            const float thick = 0.0012f + 0.0045f * std::pow(chance(number, 53), 3.0f);
            const int pieces = 6 + static_cast<int>(length / 0.06f);
            const float step = length / static_cast<float>(pieces);
            glm::vec3 place = foot.center + glm::vec3(0.0f, ground + 2.2f * foot.radius * chance(number, 54), 0.0f) +
                              0.8f * foot.radius * glm::vec3(std::cos(heading), 0.0f, std::sin(heading));
            std::vector<ThreadPoint> thread;
            for (int i = 0; i <= pieces; ++i)
            {
                const float part = static_cast<float>(i) / static_cast<float>(pieces);
                thread.push_back({place, thick * (1.0f - 0.8f * part), 0.75f * (1.0f - 0.85f * part)});
                heading += 0.55f * wander(number + 200, 9.0f * part * length);
                place += step * glm::vec3(std::cos(heading), 0.0f, std::sin(heading));
                place.y = glm::mix(place.y, ground + 0.003f, 0.45f);
            }
            addThread(thread);
        }
    }

    const std::vector<StemPath>& paths;
    const std::vector<BerryPlace>& places;
    Mold& model;
    float fewer = 1.0f;
    std::vector<Stem> stems;
    std::unordered_map<int, std::size_t> stemNumbers;
};

} // namespace

Mold growMoldOn(const std::vector<StemPath>& paths, const std::vector<BerryPlace>& places)
{
    Mold mold;
    MoldBuilder(paths, places, mold).build();
    return mold;
}

void weaveMold(const std::vector<StemPath>& paths, float detail, Mold& mold)
{
    MoldBuilder(paths, {}, mold).onlyWeave(detail);
}

StemPath stemAlong(std::vector<glm::vec3> corners, float radius, int number)
{
    // Cutting off all corners a few times makes a smooth curve.
    for (int round = 0; round < 3; ++round)
    {
        std::vector<glm::vec3> cut = {corners.front()};
        for (std::size_t i = 0; i + 1 < corners.size(); ++i)
        {
            cut.push_back(glm::mix(corners[i], corners[i + 1], 0.25f));
            cut.push_back(glm::mix(corners[i], corners[i + 1], 0.75f));
        }
        cut.push_back(corners.back());
        corners = std::move(cut);
    }

    StemPath path;
    path.stem = number;
    path.parentDirection = glm::vec3(0.0f);
    glm::vec3 side(0.3f, 0.2f, 0.93f);
    float along = 0.0f;
    const int pieces = 2;
    for (std::size_t i = 0; i + 1 < corners.size(); ++i)
    {
        const glm::vec3 direction = glm::normalize(corners[i + 1] - corners[i]);
        side = glm::normalize(side - direction * glm::dot(side, direction));
        for (int k = i == 0 ? 0 : 1; k <= pieces; ++k)
        {
            StemPoint point;
            point.center = glm::mix(corners[i], corners[i + 1], static_cast<float>(k) / static_cast<float>(pieces));
            point.side = side;
            point.other = glm::cross(direction, side);
            point.radius = radius;
            along += path.points.empty() ? 0.0f : glm::distance(path.points.back().center, point.center);
            point.along = along;
            path.points.push_back(point);
        }
    }
    return path;
}

} // namespace engine
