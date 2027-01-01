#pragma once

#include "engine/objects/lsystem.hpp"
#include "engine/rendering/renderer.hpp"
#include "photos.hpp"
#include "plants.hpp"
#include "settings.hpp"

#include <future>
#include <string>
#include <vector>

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
    // settings how far F goes, if that was to be chosen. A finished plant waits while "hold" is
    // true, and is made ready to be shown at once after that.
    void update(Settings& settings, bool hold, double seconds, engine::Renderer& renderer, engine::RenderSettings& picture);

    // The plant that stands there now.
    const PlantRecord& shown() const;

    // How the last plant turned out, and whether it could not grow.
    const std::string& message() const;
    bool failed() const;

private:
    void enterTheDark(engine::Renderer& renderer, engine::RenderSettings& picture);
    void harvest(Settings& settings, engine::Renderer& renderer);
    void show(const Settings& settings, engine::Renderer& renderer, engine::RenderSettings& picture);

    // What to make of the rules.
    struct Kind
    {
        Growth growth = Growth::Tree;
        engine::Space space = engine::Space::Flat;

        bool operator==(const Kind&) const = default;
    };

    const std::vector<engine::TreeModel> furniture = makeFurniture();
    engine::LSystem wish;
    Kind kind;
    bool waiting = false;  // the wish is not growing yet

    struct Harvest
    {
        engine::TreeModel model;
        engine::LSystem system;  // with how far F went; 0 for mold
    };
    static Harvest growNow(engine::LSystem system, Kind kind);
    std::future<Harvest> growing;
    Kind growingAs;
    bool ready = false;  // the renderer has the next plant, but does not show it yet
    PlantRecord standing;
    PlantRecord next;

    bool moldIsThere = false;
    double sinceDark = 0.0;  // seconds since the light went off
    double sinceGlow = 0.0;  // seconds since the mold began to glow
    std::string text;
    bool broken = false;
};
