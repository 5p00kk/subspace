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

Gardener::Harvest Gardener::growNow(LSystem system, Kind kind)
{
    if (kind.growth == Growth::Tree && system.step == 0.0f)
    {
        system.step = fittingStep(system);
    }
    return {grow(system, kind.growth, geometryOf(kind.space)), system.step};
}

void Gardener::update(Settings& settings, bool hold, double seconds, Renderer& renderer, RenderSettings& picture)
{
    const Look place = placeLooks[settings.place];
    const bool mold = settings.growth == Growth::Mold;
    const Kind wanted{settings.growth, mold ? Space::Flat : settings.space};
    if (wanted != kind && !(mold && hold))
    {
        if (mold && kind.growth != Growth::Mold)
        {
            enterTheDark(settings, renderer, picture);
        }
        kind = wanted;
        waiting = true;
    }
    if (!hold && growing.valid() && growing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        harvest(settings, renderer, picture);
    }
    if (waiting && !growing.valid())
    {
        waiting = false;
        growingAs = kind;
        wish.step = mold || settings.step.fit ? 0.0f : settings.step.units;
        growing = std::async(std::launch::async, growNow, wish, kind);
    }

    if (picture.look == Look::Dark)
    {
        // At first there is nothing at all. Then the terminal comes on, which is also the sign for
        // the cord, and at last the mold slowly comes out of the dark.
        const double timeToTerminal = 1.0;  // seconds
        const double timeToMold = 3.6;      // it takes a little longer until it can be seen
        sinceDark += seconds;
        sinceGlow += moldIsThere && sinceDark > timeToMold ? seconds : 0.0;
        picture.terminalGlow = static_cast<float>(glm::smoothstep(timeToTerminal, timeToTerminal + 0.4, sinceDark));
        picture.moldGlow = static_cast<float>(glm::smoothstep(0.0, 13.0, sinceGlow));
    }
    else if (picture.look != place && picture.space == kind.space)
    {
        // In another space we wait for the plant that belongs there.
        picture.look = place;
        arrange(settings, renderer, place);
    }
    if (terminalIsThere != settings.showTerminal)
    {
        arrange(settings, renderer, picture.look);
    }
}

void Gardener::arrange(const Settings& settings, Renderer& renderer, Look look, std::vector<TreeModel> models)
{
    std::vector<Tree> places = plantPlaces(look, settings.showTerminal);
    if (look == Look::Dark && !moldIsThere)
    {
        // Nobody should see the tree in there, so it is missing until the mold has grown.
        places.erase(places.begin());
    }
    terminalIsThere = settings.showTerminal;
    renderer.setTrees(std::move(places), std::move(models));
}

void Gardener::enterTheDark(const Settings& settings, Renderer& renderer, RenderSettings& picture)
{
    picture.look = Look::Dark;
    picture.space = Space::Flat;
    moldIsThere = false;
    arrange(settings, renderer, Look::Dark);
    sinceDark = 0.0;
    sinceGlow = 0.0;
}

void Gardener::harvest(Settings& settings, Renderer& renderer, RenderSettings& picture)
{
    try
    {
        Harvest result = growing.get();
        broken = false;
        if (growingAs != kind)
        {
            return;  // we want something else by now
        }
        if (settings.step.fit && !waiting && result.step > 0.0f)
        {
            settings.step = {result.step, false};
        }
        std::vector<TreeModel> models;
        models.push_back(std::move(result.model));
        models.insert(models.end(), furniture.begin(), furniture.end());
        moldIsThere = kind.growth == Growth::Mold;
        text = moldIsThere ? std::to_string(models.front().mold.berries.size()) + " berries"
                           : std::to_string(models.front().mesh.vertices.size() / 3) + " triangles";
        picture.look = moldIsThere ? Look::Dark : placeLooks[settings.place];
        picture.space = kind.space;
        arrange(settings, renderer, picture.look, std::move(models));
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
