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

    // Call once per frame. Follows the settings, and chooses the look of the picture: the
    // place of a tree, or the dark for mold, which slowly begins to glow.
    void update(const Settings& settings, double seconds, engine::Renderer& renderer, engine::RenderSettings& picture);

    // How the last plant turned out, and whether it could not grow.
    const std::string& message() const;
    bool failed() const;

private:
    void enterTheDark(engine::Renderer& renderer, engine::RenderSettings& picture);
    void harvest(engine::Look place, engine::Renderer& renderer, engine::RenderSettings& picture);

    engine::LSystem wish;
    Growth growth = Growth::Tree;  // what to make of it
    bool waiting = false;          // the wish is not growing yet

    std::future<engine::TreeModel> growing;
    Growth growingAs = Growth::Tree;

    bool moldIsThere = false;
    double glow = 0.0;  // from 0 to 1, since the mold is there
    std::string text;
    bool broken = false;
};
