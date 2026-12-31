#pragma once

#include "engine/objects/lsystem.hpp"
#include "plants.hpp"
#include "settings.hpp"

#include <random>
#include <string>
#include <vector>

// The rules of the next plant, while they are being written. The menu and the terminal beside
// the plant both change this one.
class Design
{
public:
    explicit Design(const engine::LSystem& start);

    // Takes over other rules, at a size that fits.
    void start(const engine::LSystem& system, Settings& settings);

    // The same with made-up rules.
    void makeRandom(Settings& settings);

    // Takes over what was typed. False if that makes no sense; then "mistake" says why.
    bool enter(Settings& settings);

    // Lets the plant vary, each time in another way.
    void varyAgain();

    // What to grow, once everything is entered.
    engine::LSystem plant() const;

    engine::LSystem system;  // without its variation
    RandomKind randomKind = RandomKind::Balanced;
    bool stochastic = false;
    engine::Variation variation{0.15f, 6.0f, 1};  // used if stochastic; kept from plant to plant

    // As typed, which only counts once it is entered.
    struct Rule
    {
        std::string symbol;
        std::string text;
    };
    std::string axiom;
    std::vector<Rule> rules;
    std::string mistake;

private:
    void show(const engine::LSystem& system);

    std::mt19937 random{std::random_device{}()};
};
