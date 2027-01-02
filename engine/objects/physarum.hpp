#pragma once

#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <random>

namespace engine
{

// Where the agents are at first.
enum class PhysarumStart
{
    Everywhere,
    Square,  // these two are packed in the middle
    Circle
};

// How the slime mold behaves. Lengths are in cells, and angles in degrees.
struct PhysarumRules
{
    PhysarumStart start = PhysarumStart::Everywhere;
    float agents = 0.10f;       // share of the cells that have one, up to Physarum::mostAgents
    float sensorAngle = 45.0f;  // between the sensor ahead and those beside it
    float sensorReach = 9.0f;
    float turn = 45.0f;         // towards the strongest trail, once per step
    float speed = 1.0f;
    float deposit = 5.0f;       // trail that an agent leaves behind with each move
    float fade = 0.10f;         // share of the trail that is lost in each step
    float loss = 0.05f;         // and what is lost besides, wherever there is some
    float blur = 1.0f;          // from 0 to 1, how much the trails spread to the cells beside them
    bool crowded = false;       // whether many agents fit into one cell
    float exposure = 0.25f;     // share of each step in what is shown; with less the paths of many steps add up

    float enough = 0.0f;        // trails stronger than this all smell the same, so that not everybody ends up on a few; 0 for no limit
    float softness = 1.0f;      // below 1 weak trails are shown brighter

    float variety = 1.0f;       // how many times farther than usual some agents smell, and others as much less; gives small nets in big ones

    // On a strong trail agents can behave differently. These are factors for what is above, and in
    // between it changes smoothly. A trail counts as strong if it is a few times that of a single agent.
    float strongReach = 1.0f;
    float strongAngle = 1.0f;
    float strongTurn = 1.0f;
    float strongSpeed = 1.0f;
};

// Physarum polycephalum, a slime mold: millions of simple agents on a flat grid that follow the trails of
// each other, and together grow into a net. After "Characteristics of pattern formation and
// evolution in approximations of Physarum transport networks" by Jeff Jones.
//
// All of it stays on the graphics card. The agents are the pixels of one texture, and their trails
// those of another.
class Physarum
{
public:
    explicit Physarum(const glm::ivec2& size);
    ~Physarum();
    Physarum(const Physarum&) = delete;
    Physarum& operator=(const Physarum&) = delete;

    static constexpr float mostAgents = 0.40f;

    // Starts again from nothing.
    void restart(const PhysarumRules& rules);
    void restart(const PhysarumRules& rules, const glm::ivec2& size);

    // Goes on with other rules. Where it starts from only counts for the next time.
    void change(const PhysarumRules& rules);

    // Call once per frame. Takes as many of the "stepsPerSecond" as fit into "timePerFrame", in
    // seconds. The picture is only made once, after all of them. Leaves the window as the place to draw to.
    void grow(double seconds, double stepsPerSecond, double timePerFrame);

    // One step, and a new picture of it, whatever time that takes.
    void step();
    void paint();

    // The trails, with mipmaps and from the lowest row up. They are bright where they are strong, whatever
    // the rules are. Red and green are the same.
    GLuint picture() const;

    glm::ivec2 size() const;
    int age() const;  // in steps

private:
    void allocate();
    void release();
    int agentCount() const;
    GLuint prepare(LookProgram& programs, GLuint target, const glm::ivec2& targetSize);

    LookProgram startPrograms;
    LookProgram movePrograms;
    LookProgram markPrograms;
    LookProgram spreadPrograms;
    LookProgram levelPrograms;
    LookProgram paintPrograms;
    EmptyVertices emptyVertices;

    glm::ivec2 cells;
    PhysarumRules rules;
    GLuint framebuffer = 0;
    GLuint agents[2] = {};  // place, direction, and whether it has just moved
    GLuint trails[2] = {};  // and how they are shown, without the sparks of single agents
    GLuint marks = 0;       // how many agents are in each cell, and how many have just come
    GLuint levels = 0;      // for finding out how strong the trails are
    GLuint shown = 0;
    int now = 0;            // which one of the two counts
    int steps = 0;
    std::mt19937 random;

    GLuint timer = 0;
    int timed = 0;              // steps that are being measured
    double timePerStep = 4e-3;  // seconds
    double due = 0.0;           // steps
};

} // namespace engine
