#include "engine/objects/lsystem.hpp"

#include "engine/objects/chart.hpp"
#include "engine/objects/leaf.hpp"
#include "engine/objects/mold.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine
{

namespace
{

const std::size_t mostSymbols = 2'000'000;
const std::size_t mostPieces = 40'000;
const std::size_t mostLeaves = 60'000;
const float biggest = 36.0f;  // units; the floor ends there too
const float fittingSize = 4.5f;  // units, see sizeOf()

// Where the turtle is and how it is turned. For itself, x is to its right, y ahead and z up.
struct Turtle
{
    glm::dmat4 place{1.0};
    glm::dmat4 exact{1.0};  // where it would be without variation
    std::size_t joint = 0;  // the last one it made

    void turn(float angle, float difference, const glm::dvec3& axis)
    {
        place = glm::rotate(place, static_cast<double>(angle + difference), axis);
        exact = glm::rotate(exact, static_cast<double>(angle), axis);
    }
};

// Where a leaf points, and its side. In true angles, see Chart::turned().
struct LeafPlace
{
    glm::vec3 direction;
    glm::vec3 across;
};

// A point where pieces of stem meet. Each one but the first is also the end of a piece.
struct Joint
{
    glm::vec3 position{0.0f};  // this and the direction are in the coordinates of a Chart
    glm::vec3 direction{0.0f, 1.0f, 0.0f};  // of the piece that ends here
    std::size_t parent = 0;
    std::vector<std::size_t> children;
    std::vector<LeafPlace> leaves;
    int order = 1;        // see setOrders()
    float radius = 0.0f;
};

// Reads the angle after a turn, if it has one, and moves "i" to its last symbol.
float readAngle(const std::string& orders, std::size_t& i, float usual)
{
    if (i + 1 >= orders.size() || orders[i + 1] != '(')
    {
        return glm::radians(usual);
    }
    const std::size_t end = orders.find(')', i);
    if (end == std::string::npos)
    {
        throw std::runtime_error("a ) is missing");
    }
    const std::string number = orders.substr(i + 2, end - i - 2);
    std::size_t used = 0;
    float degrees = 0.0f;
    try
    {
        degrees = std::stof(number, &used);
    }
    catch (const std::exception&)
    {
        used = 0;
    }
    if (used == 0 || used != number.size() || !std::isfinite(degrees))
    {
        throw std::runtime_error("\"" + number + "\" is not an angle");
    }
    i = end;
    return glm::radians(degrees);
}

// Draws the differences from the rules. It draws just as many whatever the variation is, so
// that changing that moves the branches smoothly.
class Chance
{
public:
    explicit Chance(const Variation& wanted)
        : variation(wanted),
          random(wanted.seed)
    {
    }

    // How long the next straight piece is, compared to its usual length.
    double length()
    {
        const double shortest = 0.1;
        return std::max(1.0 + static_cast<double>(variation.length) * normal(random), shortest);
    }

    // To add to a turn, in radians.
    float angle()
    {
        return glm::radians(variation.angle * static_cast<float>(normal(random)));
    }

private:
    Variation variation;
    std::mt19937 random;
    std::normal_distribution<double> normal;
};

// Follows the orders, with steps of some units. Every joint comes after its parent in the list.
std::vector<Joint> walk(const std::string& orders, float angle, const Chart& chart, double step,
                        const Variation& variation = {})
{
    // With variation, a second turtle follows the rules exactly. It tells which pieces are the
    // same by the rules. "shifts" has the way from its place to the real one for each joint.
    const bool varies = variation.length > 0.0f || variation.angle > 0.0f;
    Chance chance(variation);
    double length = 1.0;     // of this straight piece
    bool newPiece = true;    // the next F starts another one
    std::vector<glm::dmat4> shifts;
    std::vector<glm::vec3> exactDirections;
    if (varies)
    {
        const auto most = static_cast<std::size_t>(std::count(orders.begin(), orders.end(), 'F')) + 1;
        shifts.reserve(most);
        exactDirections.reserve(most);
        shifts.emplace_back(1.0);
        exactDirections.emplace_back(0.0f, 1.0f, 0.0f);
    }

    const glm::dvec3 right(1.0, 0.0, 0.0);
    const glm::dvec3 ahead(0.0, 1.0, 0.0);
    const glm::dvec3 up(0.0, 0.0, 1.0);
    const glm::dmat4 forward = translation(chart.geometry(), step * ahead);
    std::vector<Joint> joints(1);
    std::vector<Turtle> remembered;
    Turtle turtle;
    const auto turnBy = [&](float usual, const glm::dvec3& axis)
    {
        turtle.turn(usual, varies ? chance.angle() : 0.0f, axis);
        newPiece = true;
    };
    for (std::size_t i = 0; i < orders.size(); ++i)
    {
        switch (orders[i])
        {
        case 'F':
        {
            glm::vec3 exactDirection(0.0f);
            if (varies)
            {
                if (newPiece)
                {
                    length = chance.length();
                    newPiece = false;
                }
                const glm::vec3 before = chart.position(turtle.exact);
                turtle.exact = turtle.exact * forward;
                exactDirection = glm::normalize(chart.position(turtle.exact) - before);
                turtle.place = turtle.place * translation(chart.geometry(), length * step * ahead);
            }
            else
            {
                turtle.place = turtle.place * forward;
            }
            const glm::vec3 position = chart.position(turtle.place);
            const glm::vec3 direction = glm::normalize(position - joints[turtle.joint].position);

            // Rules often draw the same piece twice. Follow the first one instead.
            const std::vector<std::size_t>& others = joints[turtle.joint].children;
            const auto same = std::find_if(others.begin(), others.end(),
                                           [&](std::size_t other)
                                           {
                                               return varies ? glm::distance(exactDirections[other], exactDirection) < 1e-3f
                                                             : glm::distance(joints[other].direction, direction) < 1e-3f;
                                           });
            if (same != others.end())
            {
                if (varies)
                {
                    turtle.place = shifts[*same] * turtle.exact;
                }
                turtle.joint = *same;
                break;
            }
            Joint joint;
            joint.position = position;
            joint.direction = direction;
            joint.parent = turtle.joint;
            joints[turtle.joint].children.push_back(joints.size());
            turtle.joint = joints.size();
            joints.push_back(std::move(joint));
            if (varies)
            {
                shifts.push_back(turtle.place * glm::inverse(turtle.exact));
                exactDirections.push_back(exactDirection);
            }
            break;
        }
        case 'L':
        {
            const glm::mat3 turned(chart.turned(turtle.place));
            std::vector<LeafPlace>& leaves = joints[turtle.joint].leaves;
            const bool taken = std::any_of(leaves.begin(), leaves.end(),
                                           [&](const LeafPlace& leaf)
                                           {
                                               return glm::distance(leaf.direction, turned[1]) < 1e-3f;
                                           });
            if (!taken)
            {
                leaves.push_back({turned[1], -turned[0]});
            }
            break;
        }
        case '+':
            turnBy(readAngle(orders, i, angle), up);
            break;
        case '-':
            turnBy(-readAngle(orders, i, angle), up);
            break;
        case '^':
            turnBy(readAngle(orders, i, angle), right);
            break;
        case '&':
            turnBy(-readAngle(orders, i, angle), right);
            break;
        case '\\':
            turnBy(readAngle(orders, i, angle), ahead);
            break;
        case '/':
            turnBy(-readAngle(orders, i, angle), ahead);
            break;
        case '|':
            turtle.turn(glm::pi<float>(), 0.0f, up);
            newPiece = true;
            break;
        case '[':
            remembered.push_back(turtle);
            newPiece = true;
            break;
        case ']':
            if (remembered.empty())
            {
                throw std::runtime_error("there is a ] without a [");
            }
            turtle = remembered.back();
            remembered.pop_back();
            newPiece = true;
            break;
        default:
            break;
        }
    }
    if (!remembered.empty())
    {
        throw std::runtime_error("a ] is missing");
    }
    if (joints.size() == 1)
    {
        throw std::runtime_error("nothing to draw: there is no F");
    }
    return joints;
}

// Joins pieces that simply go on straight, because one long piece looks the same.
std::vector<Joint> joinStraight(const std::vector<Joint>& joints)
{
    std::vector<Joint> kept(1);
    kept.front().leaves = joints.front().leaves;
    std::vector<std::size_t> newPlace(joints.size(), 0);
    for (std::size_t i = 1; i < joints.size(); ++i)
    {
        const Joint& joint = joints[i];
        const std::size_t parent = newPlace[joint.parent];
        const bool straight = joint.parent != 0 && joints[joint.parent].children.size() == 1 &&
                              joints[joint.parent].leaves.empty() &&
                              glm::distance(joints[joint.parent].direction, joint.direction) < 1e-3f;
        if (straight)
        {
            kept[parent].position = joint.position;
            kept[parent].leaves = joint.leaves;
            newPlace[i] = parent;
            continue;
        }
        newPlace[i] = kept.size();
        kept[parent].children.push_back(kept.size());
        Joint copy;
        copy.position = joint.position;
        copy.direction = joint.direction;
        copy.parent = parent;
        copy.leaves = joint.leaves;
        kept.push_back(std::move(copy));
    }
    return kept;
}

// Horton-Strahler order, which also describes rivers: the ends of branches have order 1.
// Where the highest orders that meet are equal, the stem below gets one more. Otherwise it
// keeps the highest, so a small twig does not make a big branch any bigger.
void setOrders(std::vector<Joint>& joints)
{
    for (std::size_t i = joints.size(); i-- > 0;)
    {
        int highest = 0;
        int alike = 0;
        for (const std::size_t child : joints[i].children)
        {
            const int order = joints[child].order;
            alike = order > highest ? 1 : alike + (order == highest ? 1 : 0);
            highest = std::max(highest, order);
        }
        joints[i].order = std::max(alike > 1 ? highest + 1 : highest, 1);
    }
}

// The lower the order, the thinner the stem: each order is thinner by the same factor.
void setThickness(std::vector<Joint>& joints, float thickest, float thinnest)
{
    setOrders(joints);
    const int highest = joints.front().order;
    const float factor = highest == 1 ? 1.0f
                                      : std::max(std::pow(thinnest / thickest, 1.0f / static_cast<float>(highest - 1)), 0.5f);

    // Along a stem of one order, get thinner little by little instead of all at its end.
    std::vector<int> above(joints.size(), 0);   // pieces of the same stem that follow
    std::vector<int> below(joints.size(), 0);   // and that come before
    const auto sameStem = [&joints](std::size_t i)
    {
        return i > 0 && joints[i].order == joints[joints[i].parent].order;
    };
    for (std::size_t i = joints.size(); i-- > 1;)
    {
        if (sameStem(i))
        {
            above[joints[i].parent] = above[i] + 1;
        }
    }
    for (std::size_t i = 0; i < joints.size(); ++i)
    {
        below[i] = sameStem(i) ? below[joints[i].parent] + 1 : 0;
        const float part = static_cast<float>(below[i]) / static_cast<float>(below[i] + above[i] + 1);
        const float steps = static_cast<float>(highest - joints[i].order) + 0.6f * part;
        joints[i].radius = std::max(thickest * std::pow(factor, steps), thinnest);
    }
}

// In flat space from end to end along the longest side, and in hyperbolic space from the
// ground to the farthest tip.
float sizeOf(const std::vector<Joint>& joints, const Chart& chart)
{
    if (chart.geometry() == Geometry::Hyperbolic)
    {
        float farthest = 0.0f;
        for (const Joint& joint : joints)
        {
            const float distance = chart.distance(joint.position);
            if (!std::isfinite(distance))
            {
                return std::numeric_limits<float>::infinity();  // too far to count
            }
            farthest = std::max(farthest, distance);
        }
        return farthest;
    }
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(-std::numeric_limits<float>::max());
    for (const Joint& joint : joints)
    {
        low = glm::min(low, joint.position);
        high = glm::max(high, joint.position);
    }
    const glm::vec3 size = high - low;
    return std::max({size.x, size.y, size.z});
}

// Wraps the pieces in bark.
class StemBuilder
{
public:
    // With "wantedPaths" there is no bark. Instead, the way along each piece is added to them.
    StemBuilder(const std::vector<Joint>& plant, const Chart& plantChart, std::vector<StemPath>* wantedPaths = nullptr)
        : joints(plant),
          chart(plantChart),
          ends(plant.size()),
          pathEnds(plant.size()),
          stems(plant.size(), 0),
          paths(wantedPaths)
    {
    }

    MeshData build()
    {
        for (std::size_t i = 1; i < joints.size(); ++i)
        {
            addPiece(i);
        }
        return std::move(mesh);
    }

private:
    // The outline of a stem at a joint. The next piece goes on from it without a gap. Only the
    // center is in the chart's coordinates, all else is true sizes and angles.
    struct Ring
    {
        glm::vec3 center{0.0f};
        glm::vec3 side{1.0f, 0.0f, 0.0f};
        glm::vec3 other{0.0f, 0.0f, 1.0f};
        float radius = 0.0f;
        float along = 0.0f;  // distance from the ground, for the bark
        int sides = 0;
    };

    // The thickest child is the stem going on. The others are side branches.
    std::size_t mainChild(std::size_t joint) const
    {
        const std::vector<std::size_t>& children = joints[joint].children;
        return children.empty() ? 0
                                : *std::max_element(children.begin(), children.end(),
                                                    [this](std::size_t a, std::size_t b)
                                                    {
                                                        return joints[a].radius < joints[b].radius;
                                                    });
    }

    // A ring facing "direction", turned as little as possible from "side".
    static Ring makeRing(const glm::vec3& center, const glm::vec3& direction, const glm::vec3& side,
                         float radius, float along, int sides)
    {
        glm::vec3 across = side - direction * glm::dot(side, direction);
        if (glm::length(across) < 0.05f)
        {
            const glm::vec3 any = std::abs(direction.x) < 0.7f ? glm::vec3(1.0f, 0.0f, 0.0f)
                                                               : glm::vec3(0.0f, 0.0f, 1.0f);
            across = glm::cross(direction, any);
        }
        across = glm::normalize(across);
        return {center, across, glm::cross(direction, across), radius, along, sides};
    }

    // The true direction of a piece where it touches a joint.
    glm::vec3 directionAtJoint(std::size_t piece, std::size_t joint) const
    {
        return glm::normalize(chart.grow(joints[joint].position, joints[piece].direction));
    }

    // The direction in which a stem passes through a joint: halfway around the bend.
    glm::vec3 passing(std::size_t index) const
    {
        const glm::vec3 direction = directionAtJoint(index, index);
        const std::size_t next = mainChild(index);
        return next == 0 ? direction : halfway(direction, directionAtJoint(next, index));
    }

    // The true length of a short way between two places.
    float lengthOf(const glm::vec3& from, const glm::vec3& to) const
    {
        return glm::length(chart.grow(0.5f * (from + to), to - from));
    }

    // Turns back too sharp to be round keep their corner.
    static glm::vec3 halfway(const glm::vec3& from, const glm::vec3& to)
    {
        const glm::vec3 sum = from + to;
        return glm::length(sum) > 0.8f ? glm::normalize(sum) : to;
    }

    void addPiece(std::size_t index)
    {
        const Joint& joint = joints[index];
        const Joint& parent = joints[joint.parent];
        const bool first = joint.parent == 0;
        const bool goesOn = !first && mainChild(joint.parent) == index;
        const glm::vec3 way = joint.position - parent.position;
        const float length = lengthOf(parent.position, joint.position);
        const glm::vec3 direction = directionAtJoint(index, joint.parent);

        // The stem is a curve that leaves in one direction and arrives in another.
        const glm::vec3 leaving = first    ? direction
                                  : goesOn ? passing(joint.parent)
                                           : halfway(passing(joint.parent), direction);
        const glm::vec3 arriving = passing(index);

        // A side branch grows out of the stem with a wide foot. "reach" is about where it
        // comes out of the bark. The first stem has a foot on the ground.
        float footRadius = joint.radius;
        float reach = 0.0f;
        if (first)
        {
            footRadius = 1.6f * joint.radius;
            reach = 4.0f * joint.radius;
        }
        else if (!goesOn)
        {
            const float slope = glm::length(glm::cross(passing(joint.parent), direction));
            footRadius = std::max(joint.radius, std::min(0.9f * parent.radius, 1.8f * joint.radius));
            reach = 1.3f * parent.radius / std::max(slope, 0.3f);
        }

        Ring ring;
        if (goesOn)
        {
            ring = ends[joint.parent];
        }
        else
        {
            const int sides = std::clamp(static_cast<int>(200.0f * joint.radius), 4, 12);
            ring = makeRing(parent.position, leaving, ends[joint.parent].side, footRadius,
                            ends[joint.parent].along, sides);
        }
        const float startRadius = ring.radius;

        // A cubic curve (Hermite) and its direction. It leaves and arrives as fast as a
        // straight way would.
        const auto speed = [&](const glm::vec3& place, const glm::vec3& trueDirection)
        {
            const float straight = glm::length(chart.grow(place, way));
            return chart.shrink(place, straight * trueDirection);
        };
        const glm::vec3 leavingSpeed = speed(parent.position, leaving);
        const glm::vec3 arrivingSpeed = speed(joint.position, arriving);
        const auto centerAt = [&](float t)
        {
            return (1.0f + 2.0f * t) * (1.0f - t) * (1.0f - t) * parent.position +
                   t * t * (3.0f - 2.0f * t) * joint.position +
                   t * (1.0f - t) * (1.0f - t) * leavingSpeed - t * t * (1.0f - t) * arrivingSpeed;
        };
        const auto directionAt = [&](float t)
        {
            const glm::vec3 slope = chart.grow(centerAt(t), 6.0f * t * (1.0f - t) * way +
                                                                (1.0f - t) * (1.0f - 3.0f * t) * leavingSpeed +
                                                                t * (3.0f * t - 2.0f) * arrivingSpeed);
            return glm::length(slope) > 1e-4f * length ? glm::normalize(slope) : arriving;
        };
        const auto radiusAt = [&](float t)
        {
            const float away = t * length / std::max(reach, 1e-6f);
            return goesOn ? glm::mix(startRadius, joint.radius, t)
                          : glm::mix(joint.radius, footRadius, std::exp(-away * away));
        };
        if (paths != nullptr)
        {
            addPath(index, goesOn, length, centerAt, directionAt, radiusAt);
        }
        for (const float part : cuts(joint.radius, length, leaving, arriving, footRadius > joint.radius ? reach : 0.0f))
        {
            const glm::vec3 center = centerAt(part);
            const float along = ring.along + lengthOf(ring.center, center);
            const Ring next = makeRing(center, directionAt(part), ring.side, radiusAt(part), along, ring.sides);
            if (paths == nullptr)
            {
                joinRings(ring, next);
            }
            ring = next;
        }
        ends[index] = ring;
    }

    // Remembers the way along a piece, for the threads of a mold.
    template <typename Center, typename Direction, typename Radius>
    void addPath(std::size_t index, bool goesOn, float length, const Center& centerAt,
                 const Direction& directionAt, const Radius& radiusAt)
    {
        const std::size_t before = joints[index].parent;
        StemPath path;
        path.stem = goesOn ? stems[before] : static_cast<int>(index);
        path.parentDirection = before == 0 ? glm::vec3(0.0f) : passing(before);
        path.parentRadius = joints[before].radius;
        stems[index] = path.stem;

        Ring ring = pathEnds[before];
        if (!goesOn)
        {
            ring = makeRing(centerAt(0.0f), directionAt(0.0f), ring.side, radiusAt(0.0f), ring.along, 0);
        }
        const int pieces = std::clamp(static_cast<int>(std::ceil(length / 0.045f)), 2, 9);
        for (int i = 0; i <= pieces; ++i)
        {
            if (i > 0)
            {
                const float t = static_cast<float>(i) / static_cast<float>(pieces);
                const glm::vec3 center = centerAt(t);
                ring = makeRing(center, directionAt(t), ring.side, radiusAt(t),
                                ring.along + lengthOf(ring.center, center), 0);
            }
            path.points.push_back({ring.center, ring.side, ring.other, ring.radius, ring.along});
        }
        pathEnds[index] = ring;
        paths->push_back(std::move(path));
    }

    // Where to cut a stem into straight pieces, as parts of its length: more where it bends
    // or has a foot, and few if it is too thin to see.
    std::vector<float> cuts(float radius, float length, const glm::vec3& leaving, const glm::vec3& arriving, float reach) const
    {
        const bool thin = radius < 0.012f;
        const float bend = std::acos(std::clamp(glm::dot(leaving, arriving), -1.0f, 1.0f));
        // In hyperbolic space a stem that keeps its thickness is curved in the chart.
        const int least = chart.geometry() == Geometry::Flat ? 1 : std::clamp(static_cast<int>(length / 1.5f), 1, 4);
        const int pieces = std::clamp(static_cast<int>(std::ceil(bend / glm::radians(9.0f))), least, thin ? std::max(least, 2) : 6);
        std::vector<float> parts;
        for (int i = 1; i <= pieces; ++i)
        {
            parts.push_back(static_cast<float>(i) / static_cast<float>(pieces));
        }
        if (!thin && reach > 0.0f)
        {
            for (const float place : {0.4f, 0.8f, 1.2f, 1.8f})
            {
                parts.push_back(place * reach / length);
            }
        }
        std::sort(parts.begin(), parts.end());
        std::vector<float> kept;
        for (const float part : parts)
        {
            if (part <= 0.97f && (kept.empty() || part - kept.back() > 0.02f))
            {
                kept.push_back(part);
            }
        }
        kept.push_back(1.0f);
        return kept;
    }

    void joinRings(const Ring& low, const Ring& high)
    {
        for (int i = 0; i < low.sides; ++i)
        {
            const MeshVertex a = corner(low, i);
            const MeshVertex b = corner(low, i + 1);
            const MeshVertex c = corner(high, i + 1);
            const MeshVertex d = corner(high, i);
            mesh.vertices.insert(mesh.vertices.end(), {a, b, c, a, c, d});
        }
    }

    MeshVertex corner(const Ring& ring, int number) const
    {
        const float around = static_cast<float>(number) / static_cast<float>(ring.sides);
        const float angle = around * glm::two_pi<float>();
        const glm::vec3 out = ring.side * std::cos(angle) + ring.other * std::sin(angle);
        return {ring.center + chart.shrink(ring.center, out * ring.radius), ring.along,
                chart.normal(ring.center, out), 10.0f + around};
    }

    const std::vector<Joint>& joints;
    const Chart chart;
    std::vector<Ring> ends;
    std::vector<Ring> pathEnds;  // the same for the paths, which have more points
    std::vector<int> stems;      // the number of the stem that each piece belongs to
    std::vector<StemPath>* paths;
    MeshData mesh;
};

// Finds out where the leaves are and how much room they take. Returns how many there are.
std::size_t measureCrown(const std::vector<Joint>& joints, TreeModel& model)
{
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(-std::numeric_limits<float>::max());
    std::size_t count = 0;
    for (const Joint& joint : joints)
    {
        if (!joint.leaves.empty())
        {
            low = glm::min(low, joint.position);
            high = glm::max(high, joint.position);
            count += joint.leaves.size();
        }
    }
    if (count > mostLeaves)
    {
        throw std::runtime_error("the plant has too many leaves: " + std::to_string(count));
    }
    if (count == 0)
    {
        model.crownRadius = 0.01f;  // bare branches let the sky light in everywhere
        return 0;
    }
    model.crownCenter = 0.5f * (low + high);
    model.crownRadius = 0.5f * glm::length(high - low) / std::sqrt(3.0f) + 0.2f;
    return count;
}

void placeLeaves(const std::vector<Joint>& joints, const Chart& chart, float length, TreeModel& model)
{
    measureCrown(joints, model);
    int number = 0;
    for (const Joint& joint : joints)
    {
        for (const LeafPlace& leaf : joint.leaves)
        {
            // Start at the bark, not inside. Neighbours differ in colour.
            const glm::vec3 stem = joint.position + chart.shrink(joint.position, 0.8f * joint.radius * leaf.direction);
            const std::size_t first = model.mesh.vertices.size();
            addLeaf(model.mesh, {stem, leaf.direction, leaf.across, length, 0.27f * length, 7 * number % 16},
                    model.crownCenter);
            for (std::size_t i = first; i < model.mesh.vertices.size(); ++i)
            {
                MeshVertex& vertex = model.mesh.vertices[i];
                vertex.position = stem + chart.shrink(stem, vertex.position - stem);
                vertex.normal = chart.normal(stem, vertex.normal);
            }
            ++number;
        }
    }
}

} // namespace

// Stems are this much thinner here than in the other looks, so that they stay lines.
static const float lineShare = 0.16f;

// Only the middle of every stem, and a dot on a short stalk for every leaf.
static LineDrawing drawPlant(const std::vector<Joint>& joints, const Chart& chart, float leafLength)
{
    LineDrawing drawing;
    int highest = 1;
    for (const Joint& joint : joints)
    {
        highest = std::max(highest, joint.order);
    }
    for (std::size_t i = 0; i < joints.size(); ++i)
    {
        const Joint& joint = joints[i];
        if (i > 0)
        {
            // Twigs are a bit darker, or a dense crown would be one white patch.
            const float light = glm::mix(0.6f, 1.0f, static_cast<float>(joint.order - 1) / static_cast<float>(std::max(highest - 1, 1)));
            drawing.lines.push_back({glm::vec4(joints[joint.parent].position, 1.0f), glm::vec4(joint.position, 1.0f), light, lineShare * joint.radius});
        }
        for (const LeafPlace& leaf : joint.leaves)
        {
            const glm::vec3 place = joint.position + chart.shrink(joint.position, 0.5f * leafLength * leaf.direction);
            drawing.lines.push_back({glm::vec4(joint.position, 1.0f), glm::vec4(place, 1.0f), 0.6f});
            drawing.dots.push_back({place, 0.015f * leafLength});
        }
    }
    return drawing;
}

std::string expand(const LSystem& system)
{
    std::string orders = system.axiom;
    for (int step = 0; step < system.steps; ++step)
    {
        std::string next;
        for (const char symbol : orders)
        {
            const auto rule = system.rules.find(symbol);
            if (rule == system.rules.end())
            {
                next += symbol;
            }
            else
            {
                next += rule->second;
            }
            if (next.size() > mostSymbols)
            {
                throw std::runtime_error("the plant gets too big at step " + std::to_string(step + 1));
            }
        }
        orders = std::move(next);
    }
    return orders;
}

// How big the plant is in flat space if F is one unit.
static float sizeOfUnitPlant(const std::string& orders, float angle)
{
    const Chart flat(Geometry::Flat);
    return sizeOf(walk(orders, angle, flat, 1.0), flat);
}

float fittingStep(const LSystem& system)
{
    return fittingSize / sizeOfUnitPlant(expand(system), system.angle);
}

struct Plant
{
    std::vector<Joint> joints;
    float size;  // in flat space, which stems and leaves are compared to in both spaces
};

static Plant makePlant(const LSystem& system, const Chart& chart)
{
    const std::string orders = expand(system);
    const float unitSize = sizeOfUnitPlant(orders, system.angle);
    const float step = system.step > 0.0f ? system.step : fittingSize / unitSize;
    Plant plant{joinStraight(walk(orders, system.angle, chart, step, system.variation)), step * unitSize};
    if (plant.joints.size() > mostPieces)
    {
        throw std::runtime_error("the plant has too many branches: " + std::to_string(plant.joints.size()));
    }
    if (sizeOf(plant.joints, chart) > biggest)
    {
        throw std::runtime_error("the plant gets too big, try a shorter F");
    }
    const float thickest = system.thickness * plant.size;
    setThickness(plant.joints, thickest, 0.095f * thickest);  // so all of it scales, down to the last twigs
    return plant;
}

TreeModel growPlant(const LSystem& system, Geometry geometry)
{
    const Chart chart(geometry);
    const Plant plant = makePlant(system, chart);
    TreeModel model;
    model.mesh = StemBuilder(plant.joints, chart).build();
    placeLeaves(plant.joints, chart, system.leafSize * plant.size, model);
    model.drawing = drawPlant(plant.joints, chart, system.leafSize * plant.size);
    model.drawing.boldness = system.thickness / LSystem().thickness;
    model.nodes = sortForRays(model.mesh);
    return model;
}

TreeModel growMold(const LSystem& system)
{
    const Chart chart(Geometry::Flat);
    LSystem fitting = system;
    fitting.step = 0.0f;
    const Plant plant = makePlant(fitting, chart);
    const std::vector<Joint>& joints = plant.joints;
    TreeModel model;
    std::vector<BerryPlace> berries;
    if (measureCrown(joints, model) == 0)
    {
        model.crownCenter = glm::vec3(0.0f, 0.4f * fittingSize, 0.0f);
        model.crownRadius = 0.4f * fittingSize;
    }
    for (const Joint& joint : joints)
    {
        for (const LeafPlace& leaf : joint.leaves)
        {
            berries.push_back({joint.position, leaf.direction, system.leafSize * fittingSize});
        }
    }

    std::vector<StemPath> paths;
    StemBuilder(joints, chart, &paths).build();
    model.mold = growMoldOn(paths, berries);

    // Everything that searches trees with rays needs a triangle. This one is under the ground.
    for (const glm::vec3& corner : {glm::vec3(0.0f, -0.5f, 0.0f), glm::vec3(0.001f, -0.499f, 0.0f), glm::vec3(0.0f, -0.5f, 0.001f)})
    {
        model.mesh.vertices.push_back({corner, 0.0f, glm::vec3(0.0f, 1.0f, 0.0f), 10.0f});
    }
    model.nodes = sortForRays(model.mesh);
    return model;
}

} // namespace engine
