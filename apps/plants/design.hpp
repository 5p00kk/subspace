#pragma once

#include "engine/objects/lsystem.hpp"
#include "plants.hpp"
#include "settings.hpp"

#include <random>
#include <string>
#include <vector>

// Thickness and leaf size are shown as multiples of these.
inline const float usualThickness = engine::LSystem().thickness;
inline const float usualLeafSize = engine::LSystem().leafSize;

// The scale from 0 to 100 that such a variation comes from, see Design::variety.
int varietyOf(const engine::Variation& variation);

// The rules of the next plant, while they are being written. The menu and the terminal beside
// the plant both change this one.
class Design
{
public:
    explicit Design(const engine::LSystem& start);

    // Takes over other rules, at a size that fits.
    void start(const engine::LSystem& system, Settings& settings);

    // Takes over exactly this plant, with its step and its variation.
    void restore(const engine::LSystem& system, Settings& settings);

    // Another one with made-up rules.
    void makeRandom(Settings& settings);

    // Takes over what was typed. False if that makes no sense; then "mistake" says why.
    bool enter(Settings& settings);

    // Lets the plant vary, each time in another way. Until followRules(), or until there are
    // other rules.
    void varyAgain();
    void followRules();

    // What to grow, once everything is entered.
    engine::LSystem plant() const;

    engine::LSystem system;  // without its variation
    RandomKind randomKind = RandomKind::Balanced;
    int variety = 30;  // from 0 to 100, how much plants vary when they do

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

    bool varies = false;
    unsigned seed = 0;  // of the variation
    std::mt19937 random{std::random_device{}()};
};
