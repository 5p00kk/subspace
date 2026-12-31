#include "gardener.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>
#include <vector>

using namespace engine;

Gardener::Gardener(const LSystem& start)
    : wish(start)
{
}

void Gardener::plant(const LSystem& system)
{
    wish = system;
    waiting = true;
}

void Gardener::update(const Settings& settings, double seconds, Renderer& renderer, RenderSettings& picture)
{
    const Look place = placeLooks[settings.place];
    if (settings.growth != growth)
    {
        growth = settings.growth;
        waiting = true;
        if (growth == Growth::Mold)
        {
            enterTheDark(renderer, picture);
        }
    }
    if (growing.valid() && growing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        harvest(place, renderer, picture);
    }
    if (waiting && !growing.valid())
    {
        waiting = false;
        growingAs = growth;
        growing = std::async(std::launch::async, grow, wish, growth);
    }

    if (picture.look == Look::Dark)
    {
        const double timeToGlow = 9.0;  // seconds
        glow = moldIsThere ? std::min(glow + seconds / timeToGlow, 1.0) : 0.0;
        picture.moldGlow = static_cast<float>(glm::smoothstep(0.0, 1.0, glow));
    }
    else if (picture.look != place)
    {
        picture.look = place;
        renderer.setTrees(plantPlaces(place));
    }
}

void Gardener::enterTheDark(Renderer& renderer, RenderSettings& picture)
{
    // Nobody should see the tree in here, so there is nothing until the mold has grown.
    picture.look = Look::Dark;
    renderer.setTrees({});
    moldIsThere = false;
}

void Gardener::harvest(Look place, Renderer& renderer, RenderSettings& picture)
{
    try
    {
        std::vector<TreeModel> models;
        models.push_back(growing.get());
        broken = false;
        if (growingAs != growth)
        {
            return;  // we want something else by now
        }
        moldIsThere = growth == Growth::Mold;
        text = moldIsThere ? std::to_string(models.front().mold.berries.size()) + " berries"
                           : std::to_string(models.front().mesh.vertices.size() / 3) + " triangles";
        picture.look = moldIsThere ? Look::Dark : place;
        renderer.setTrees(plantPlaces(picture.look), std::move(models));
    }
    catch (const std::exception& error)
    {
        // The old plant stays.
        text = std::string("This does not grow: ") + error.what();
        broken = true;
    }
}

const std::string& Gardener::message() const
{
    return text;
}

bool Gardener::failed() const
{
    return broken;
}
