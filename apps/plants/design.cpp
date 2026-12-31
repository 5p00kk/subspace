#include "design.hpp"

#include <algorithm>
#include <cmath>

using namespace engine;

Design::Design(const LSystem& start)
{
    show(start);
}

void Design::start(const LSystem& newSystem, Settings& settings)
{
    show(newSystem);
    followRules();
    settings.step.fit = true;
}

void Design::restore(const LSystem& old, Settings& settings)
{
    start(old, settings);
    system.variation = {};
    system.step = 0.0f;
    if (old.step > 0.0f)
    {
        settings.step = {old.step, false};
    }
    varies = old.variation.length > 0.0f || old.variation.angle > 0.0f;
    if (varies)
    {
        variety = varietyOf(old.variation);
        seed = old.variation.seed;
    }
}

void Design::makeRandom(Settings& settings)
{
    LSystem next = randomPlant(random, randomKind);
    next.thickness = system.thickness;
    next.leafSize = system.leafSize;
    start(next, settings);
}

void Design::show(const LSystem& newSystem)
{
    system = newSystem;
    axiom = system.axiom;
    rules.clear();
    for (const auto& [symbol, text] : system.rules)
    {
        rules.push_back({std::string(1, symbol), text});
    }
    mistake.clear();
}

bool Design::enter(Settings& settings)
{
    std::map<char, std::string> entered;
    for (const Rule& rule : rules)
    {
        if (rule.symbol.empty() && rule.text.empty())
        {
            continue;
        }
        if (rule.symbol.size() != 1)
        {
            mistake = "A rule needs exactly one symbol in front of the =";
            return false;
        }
        if (!entered.emplace(rule.symbol.front(), rule.text).second)
        {
            mistake = "There are two rules for " + rule.symbol;
            return false;
        }
    }
    mistake.clear();
    if (axiom != system.axiom || entered != system.rules)
    {
        system.axiom = axiom;
        system.rules = entered;
        settings.step.fit = true;
    }
    return true;
}

void Design::varyAgain()
{
    ++seed;
    varies = true;
}

void Design::followRules()
{
    varies = false;
}

// Small numbers are for fine differences, and at 100 hardly anything is left of the rules.
static Variation variationFor(int variety, unsigned seed)
{
    const float part = std::pow(static_cast<float>(variety) / 100.0f, 1.5f);
    return {0.7f * part, 45.0f * part, seed};
}

// The opposite.
int varietyOf(const Variation& variation)
{
    return std::clamp(static_cast<int>(std::lround(100.0f * std::pow(variation.angle / 45.0f, 2.0f / 3.0f))), 0, 100);
}

LSystem Design::plant() const
{
    LSystem result = system;
    result.variation = varies ? variationFor(variety, seed) : Variation();
    return result;
}
