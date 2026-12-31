#include "design.hpp"

using namespace engine;

Design::Design(const LSystem& start)
{
    show(start);
}

void Design::start(const LSystem& newSystem, Settings& settings)
{
    show(newSystem);
    settings.step.fit = true;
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
    if (stochastic)
    {
        ++variation.seed;
    }
    stochastic = true;
}

LSystem Design::plant() const
{
    LSystem result = system;
    result.variation = stochastic ? variation : Variation();
    return result;
}
