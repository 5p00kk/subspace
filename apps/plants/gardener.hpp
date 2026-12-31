#pragma once

#include "engine/objects/lsystem.hpp"
#include "engine/rendering/renderer.hpp"
#include "plants.hpp"
#include "settings.hpp"

#include <future>
#include <string>

// Grows plants on another thread, so that walking stays smooth, and then puts them in the
// scene. If the wishes change faster than plants grow, only the latest one counts.
class Gardener
{
public:
    // "start" is the plant that is already there.
    explicit Gardener(const engine::LSystem& start);

    // Grow this one next.
    void plant(const engine::LSystem& system);

    // Call once per frame. Follows the settings, and chooses the look and the space of the
    // picture: those of a tree, or the dark for mold, which slowly begins to glow. Tells the
    // settings how far F goes, if that was to be chosen.
    void update(Settings& settings, double seconds, engine::Renderer& renderer, engine::RenderSettings& picture);

    // How the last plant turned out, and whether it could not grow.
    const std::string& message() const;
    bool failed() const;

private:
    void enterTheDark(engine::Renderer& renderer, engine::RenderSettings& picture);
    void harvest(Settings& settings, engine::Renderer& renderer, engine::RenderSettings& picture);

    // What to make of the rules.
    struct Kind
    {
        Growth growth = Growth::Tree;
        engine::Space space = engine::Space::Flat;

        bool operator==(const Kind&) const = default;
    };

    engine::LSystem wish;
    Kind kind;
    bool waiting = false;  // the wish is not growing yet

    struct Harvest
    {
        engine::TreeModel model;
        float step = 0.0f;  // how far F went; 0 for mold
    };
    static Harvest growNow(engine::LSystem system, Kind kind);
    std::future<Harvest> growing;
    Kind growingAs;

    bool moldIsThere = false;
    double glow = 0.0;  // from 0 to 1, since the mold is there
    std::string text;
    bool broken = false;
};
