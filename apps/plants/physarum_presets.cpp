#include "physarum_presets.hpp"

using namespace engine;

static std::vector<Preset> makePresets()
{
    PhysarumRules labyrinth;
    labyrinth.sensorAngle = 102.0f;
    labyrinth.sensorReach = 14.0f;
    labyrinth.turn = 39.0f;

    PhysarumRules sponge;
    sponge.agents = 0.30f;
    sponge.sensorAngle = 30.0f;
    sponge.sensorReach = 18.0f;
    sponge.turn = 12.0f;
    sponge.blur = 0.15f;
    sponge.fade = 0.05f;
    sponge.loss = 0.0f;
    sponge.exposure = 0.02f;
    sponge.softness = 0.8f;

    // Nets within nets. The holes grow for a long time.
    PhysarumRules tissue;
    tissue.agents = 0.30f;
    tissue.sensorReach = 30.0f;
    tissue.variety = 6.0f;
    tissue.blur = 0.5f;
    tissue.fade = 0.02f;
    tissue.loss = 0.0f;
    tissue.exposure = 0.04f;
    tissue.softness = 0.8f;

    // Bundles of fine fibres.
    PhysarumRules muscle;
    muscle.agents = 0.35f;
    muscle.sensorAngle = 25.0f;
    muscle.sensorReach = 15.0f;
    muscle.turn = 12.0f;
    muscle.variety = 5.0f;
    muscle.crowded = true;
    muscle.enough = 15.0f;
    muscle.blur = 0.3f;
    muscle.fade = 0.04f;
    muscle.loss = 0.0f;
    muscle.exposure = 0.03f;
    muscle.softness = 0.6f;

    // Skins that are stretched between the corners.
    PhysarumRules tendons = muscle;
    tendons.sensorReach = 30.0f;
    tendons.enough = 20.0f;
    tendons.fade = 0.025f;
    tendons.exposure = 0.02f;

    PhysarumRules nerves = muscle;
    nerves.sensorAngle = 70.0f;
    nerves.variety = 2.0f;
    nerves.enough = 20.0f;
    nerves.fade = 0.06f;

    // Every wall is double.
    PhysarumRules comb = nerves;
    comb.agents = 0.30f;
    comb.sensorReach = 25.0f;
    comb.fade = 0.05f;

    // A dense core with big holes around it, and ever fainter nets.
    PhysarumRules star;
    star.start = PhysarumStart::Circle;
    star.agents = 0.05f;
    star.sensorReach = 24.0f;
    star.variety = 1.5f;
    star.speed = 2.0f;
    star.loss = 0.005f;
    star.exposure = 0.06f;
    star.softness = 0.6f;

    PhysarumRules sun;
    sun.start = PhysarumStart::Circle;
    sun.agents = 0.12f;
    sun.sensorReach = 15.0f;
    sun.variety = 5.0f;
    sun.speed = 2.0f;
    sun.blur = 0.5f;
    sun.fade = 0.03f;
    sun.loss = 0.0f;
    sun.exposure = 0.05f;
    sun.softness = 0.6f;

    return {{"TISSUE", 3840, tissue}, {"MUSCLE", 1920, muscle}, {"TENDONS", 3840, tendons}, {"NERVES", 1920, nerves}, {"COMB", 3840, comb},
            {"SPONGE", 1920, sponge}, {"LABYRINTH", 1920, labyrinth}, {"STAR", 1920, star}, {"SUN", 1920, sun}, {"NET", 3840, PhysarumRules()}};
}

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all = makePresets();
    return all;
}

const std::vector<NamedColor>& moldColors()
{
    const glm::vec3 black(0.0030f, 0.0036f, 0.0042f);
    static const std::vector<NamedColor> all = {
        {"WHITE", {black, glm::vec3(0.60f, 0.64f, 0.68f), glm::vec3(0.70f)}},
        {"BONE", {{0.0060f, 0.0035f, 0.0025f}, {0.62f, 0.44f, 0.27f}, {0.55f, 0.58f, 0.52f}}},
        {"PAPER", {{0.62f, 0.60f, 0.55f}, {0.040f, 0.036f, 0.034f}, {-0.030f, -0.028f, -0.026f}}},  // dark on white
        {"GOLD", {{0.0025f, 0.0040f, 0.0045f}, {1.0f, 0.56f, 0.035f}, {0.45f, 0.55f, 0.35f}}},
        {"FLESH", {{0.0120f, 0.0015f, 0.0020f}, {0.80f, 0.095f, 0.070f}, {0.45f, 0.62f, 0.50f}}},
        {"ICE", {{0.0015f, 0.0040f, 0.0090f}, {0.055f, 0.34f, 0.80f}, {0.75f, 0.70f, 0.45f}}}};
    return all;
}
