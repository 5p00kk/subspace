#include "plants.hpp"

#include "engine/objects/ground.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/terminal.hpp"

#include <algorithm>
#include <string>
#include <utility>

using namespace engine;

LSystem flatPlant()
{
    LSystem system;
    system.axiom = "X";
    system.rules = {{'X', "F-[[X]+X]+F[+FX]-X"}, {'F', "FF"}};
    system.steps = 6;
    system.angle = 8.0f;
    return system;
}

LSystem roundPlant()
{
    LSystem system = flatPlant();
    system.rules['X'] = "F-[[X]/(120)+X]+F[/(120)+FX]/(120)-XL";
    system.angle = 16.0f;
    return system;
}

LSystem forkingPlant()
{
    LSystem system;
    system.axiom = "X";
    system.rules = {{'X', "F/(40)[&X][/(120)&X][/(240)&X][&L]/(72)[&L]/(72)[&L]/(72)[&L]/(72)[&L]"}};
    system.steps = 7;
    system.angle = 45.0f;
    system.leafSize = 0.05f;
    return system;
}

static int between(std::mt19937& random, int low, int high)
{
    return std::uniform_int_distribution<int>(low, high)(random);
}

static bool chance(std::mt19937& random, int percent)
{
    return between(random, 1, 100) <= percent;
}

static std::string inBrackets(int degrees)
{
    return "(" + std::to_string(degrees) + ")";
}

// Branches of one kind, spread evenly around the stem.
static std::string balancedRule(std::mt19937& random)
{
    const std::string branches[] = {"[+X]", "[+X]", "[+FX]", "[+F-X]", "[+F[+X]-X]"};
    const bool leavesOnStem = chance(random, 35);
    std::string rule = "F";
    const int levels = between(random, 1, 2);
    for (int level = 0; level < levels; ++level)
    {
        const std::string& branch = branches[between(random, 0, 4)];
        const int count = levels == 1 ? between(random, 2, 4) : between(random, 1, 3);
        for (int i = 0; i < count; ++i)
        {
            rule += (i > 0 ? "/" + inBrackets(360 / count) : "") + branch;
        }
        if (leavesOnStem)
        {
            rule += "[+(50)L][-(50)L]";
        }

        // The next ones grow in the gaps between these.
        rule += "/" + inBrackets(count == 1 ? between(random, 100, 170) : 180 / count) + "F";
    }
    return rule + (chance(random, 85) ? "XL" : "X");
}

// Any symbols in any order. Only the brackets have to match.
static std::string wildRule(std::mt19937& random)
{
    const std::string turns = "+-&^/\\";
    std::string rule = "F";
    int open = 0;
    const int length = between(random, 8, 22);
    for (int i = 0; i < length; ++i)
    {
        const int pick = between(random, 1, 100);
        if (pick <= 22)
        {
            rule += "F";
        }
        else if (pick <= 36)
        {
            rule += "X";
        }
        else if (pick <= 44)
        {
            rule += "L";
        }
        else if (pick <= 74)
        {
            rule += turns[static_cast<std::size_t>(between(random, 0, 5))];
            if (chance(random, 50))
            {
                rule += inBrackets(between(random, 5, 120));
            }
        }
        else if (pick <= 88 || open == 0)
        {
            rule += "[";
            ++open;
        }
        else
        {
            rule += "]";
            --open;
        }
    }

    // Without two of these it would not branch.
    rule += "X" + std::string(static_cast<std::size_t>(open), ']') + "+FXL";
    return rule;
}

LSystem randomPlant(std::mt19937& random, RandomKind kind)
{
    const bool wild = kind == RandomKind::Wild;
    const std::string rule = wild ? wildRule(random) : balancedRule(random);
    LSystem system;
    system.axiom = "X";
    system.rules = {{'X', rule}, {'F', "FF"}};
    system.angle = static_cast<float>(wild ? between(random, 8, 60) : between(random, 16, 38));

    // As many steps as fit: each one multiplies the plant by the number of X in the rule.
    const auto copies = std::count(rule.begin(), rule.end(), 'X');
    const long most = wild ? 2000 : 5000;
    long total = copies;
    system.steps = 1;
    while (system.steps < 7 && total * copies <= most)
    {
        total *= copies;
        ++system.steps;
    }
    return system;
}

std::vector<Tree> plantPlaces(Look look)
{
    const glm::vec3 green(0.085f, 0.165f, 0.030f);
    const float ground = look == Look::Dark || look == Look::Glitch ? 0.0f : look == Look::Lab ? labPlanterTop : groundIn(look)(0.0f, 0.0f);
    std::vector<Tree> places = {{{0.0f, ground - 0.08f, 0.0f}, 0.0f, 1.0f, 0, green}};
    if (look == Look::Glitch)
    {
        places.front().position.y = ground;  // the floor would not hide what is below it
    }
    places.push_back(terminalPlace(look));
    if (look == Look::Dark)
    {
        places.push_back(cordPlace());
    }
    return places;
}

Tree terminalPlace(Look look)
{
    const glm::vec2 beside(3.9f, 2.2f);  // it faces where we start
    const float floor = isRoom(look) || look == Look::Glitch ? 0.0f : groundIn(look)(beside.x, beside.y) - 0.03f;
    const glm::vec3 leaves = look == Look::Pretty ? glm::vec3(0.300f, 0.205f, 0.085f) : glm::vec3(0.075f, 0.150f, 0.028f);  // dry in the desert
    return {{beside.x, floor, beside.y}, -0.68f, 1.0f, look == Look::Dark ? 2 : 1, leaves};
}

Tree cordPlace()
{
    return {{-3.4f, 0.0f, 2.2f}, 0.0f, 1.0f, 3, glm::vec3(0.0f)};
}

std::vector<TreeModel> makeFurniture()
{
    return {makeTerminal(), makeMoldyTerminal(), makeCord()};
}

TreeModel grow(const LSystem& system, Growth growth, Geometry geometry)
{
    return growth == Growth::Mold ? growMold(system) : growPlant(system, geometry);
}

Scene makePlantScene(const LSystem& system, Look look, Growth growth)
{
    Scene scene;
    scene.trees = plantPlaces(look);
    scene.treeModels.push_back(grow(system, growth));
    for (TreeModel& model : makeFurniture())
    {
        scene.treeModels.push_back(std::move(model));
    }
    return scene;
}
