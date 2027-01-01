#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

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
    float agents = 0.10f;       // share of the cells that have one
    float sensorAngle = 45.0f;  // between the sensor ahead and those beside it
    float sensorReach = 9.0f;
    float turn = 45.0f;         // towards the strongest trail, once per step
    float speed = 1.0f;
    float deposit = 5.0f;       // trail that an agent leaves behind with each move
    float fade = 0.10f;         // share of the trail that is lost in each step
    float loss = 0.05f;         // and what is lost besides, wherever there is some
};

// Physarum polycephalum, a slime mold: many simple agents on a flat grid that follow the trails of
// each other, and together grow into a net. After "Characteristics of pattern formation and
// evolution in approximations of Physarum transport networks" by Jeff Jones. Knows nothing about
// graphics.
class Physarum
{
public:
    Physarum(int width, int height, const PhysarumRules& rules, std::uint32_t seed);

    void step();

    // From the lowest row up, one value for each cell. Never negative.
    const std::vector<float>& trail() const;

private:
    struct Agent
    {
        float x;
        float y;
        float angle;  // radians
    };
    float randomAngle();
    int cellAt(float x, float y) const;  // or -1 outside
    float trailAt(float x, float y) const;
    void move(Agent& agent);
    void sense(Agent& agent);
    void spread();

    int width;
    int height;
    PhysarumRules rules;
    std::mt19937 random;
    std::vector<Agent> agents;
    std::vector<std::uint8_t> taken;  // only one agent fits into a cell
    std::vector<float> trails;
    std::vector<float> rowSums;       // for spread()
};

// Lets one grow on a thread of its own, as a step takes too long to do it between two frames.
class PhysarumGrowth
{
public:
    PhysarumGrowth(int width, int height);
    ~PhysarumGrowth();
    PhysarumGrowth(const PhysarumGrowth&) = delete;
    PhysarumGrowth& operator=(const PhysarumGrowth&) = delete;

    // Starts again from nothing.
    void restart(const PhysarumRules& rules);

    // While it is paused it costs nothing. It can still be restarted, and then shows its first step.
    void pause(bool wanted);

    // Gets the newest picture, if there is one since the last call: a byte per cell, from the lowest
    // row up. Returns whether there was.
    bool takePicture(std::vector<std::uint8_t>& picture);

    // How many steps it has grown.
    int age() const;

private:
    void run();
    void paint(const std::vector<float>& trail);

    const int width;
    const int height;
    std::vector<float> smooth;  // the trail as it is shown, without the sparks of single agents
    float brightest = 0.0f;
    std::vector<std::uint8_t> canvas;
    std::atomic<int> steps = 0;

    std::mutex mutex;  // for all below
    std::condition_variable changed;
    PhysarumRules rules;
    bool restarting = true;
    bool paused = false;
    bool ending = false;
    bool fresh = false;
    std::vector<std::uint8_t> newest;

    std::thread thread;  // the last one, because it uses all others
};

} // namespace engine
