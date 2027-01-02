#include "gardener.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>
#include <vector>

using namespace engine;

Gardener::Gardener(const LSystem& start)
    : wish(start),
      standing{start}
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
    return {grow(system, kind.growth, geometryOf(kind.space)), system};
}

void Gardener::update(Settings& settings, bool hold, double seconds, Renderer& renderer, RenderSettings& picture)
{
    const Look place = placeLooks[settings.place];
    const bool mold = settings.growth == Growth::Mold;
    const Kind wanted{settings.growth, mold || !existsIn(place, settings.space) ? Space::Flat : settings.space};
    if (wanted != kind && !(mold && hold))
    {
        if (mold && kind.growth != Growth::Mold)
        {
            enterTheDark(renderer, picture);
        }
        kind = wanted;
        waiting = true;
    }
    if (growing.valid() && growing.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        harvest(settings, renderer);
    }
    if (ready && !hold)
    {
        show(settings, renderer, picture);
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
        const double timeToMold = 1.9;      // it takes a little longer until it can be seen
        sinceDark += seconds;
        sinceGlow += moldIsThere && sinceDark > timeToMold ? seconds : 0.0;
        picture.terminalGlow = static_cast<float>(glm::smoothstep(timeToTerminal, timeToTerminal + 0.4, sinceDark));
        picture.moldGlow = static_cast<float>(glm::smoothstep(0.0, 8.7, sinceGlow));
    }
    else if (picture.look != place && picture.space == kind.space && !renderer.isPreparing())
    {
        // In another space we wait for the plant that belongs there, and always for the place itself.
        picture.look = place;
        standing.place = settings.place;  // the same plant, but photos of it are from here
        renderer.setTrees(plantPlaces(place));
    }
}

void Gardener::enterTheDark(Renderer& renderer, RenderSettings& picture)
{
    picture.look = Look::Dark;
    picture.space = Space::Flat;
    // Nobody should see the tree in here, so it is not there until the mold has grown.
    renderer.setTrees({terminalPlace(Look::Dark), cordPlace()});
    moldIsThere = false;
    sinceDark = 0.0;
    sinceGlow = 0.0;
}

void Gardener::harvest(Settings& settings, Renderer& renderer)
{
    try
    {
        Harvest result = growing.get();
        broken = false;
        if (growingAs != kind)
        {
            return;  // we want something else by now
        }
        if (settings.step.fit && !waiting && result.system.step > 0.0f)
        {
            settings.step = {result.system.step, false};
        }
        next = {result.system, kind.growth, kind.space, settings.place};
        std::vector<TreeModel> models;
        models.push_back(std::move(result.model));
        models.insert(models.end(), furniture.begin(), furniture.end());
        const bool mold = kind.growth == Growth::Mold;
        text = mold ? std::to_string(models.front().mold.berries.size()) + " berries"
                           : std::to_string(models.front().mesh.vertices.size() / 3) + " triangles";
        const Look look = mold ? Look::Dark : placeLooks[settings.place];
        renderer.prepareTrees(plantPlaces(look), std::move(models), look, kind.space);
        ready = true;
    }
    catch (const std::exception& error)
    {
        // The old plant stays.
        text = std::string("This does not grow: ") + error.what();
        broken = true;
    }
}

void Gardener::show(const Settings& settings, Renderer& renderer, RenderSettings& picture)
{
    ready = false;
    if (next.growth != kind.growth || next.space != kind.space || next.place != settings.place)
    {
        waiting = true;  // we want it somewhere else by now
        return;
    }
    standing = next;
    moldIsThere = kind.growth == Growth::Mold;
    picture.look = moldIsThere ? Look::Dark : placeLooks[settings.place];
    picture.space = kind.space;
    renderer.showNextTrees();
}

const PlantRecord& Gardener::shown() const
{
    return standing;
}

const std::string& Gardener::message() const
{
    return text;
}

bool Gardener::failed() const
{
    return broken;
}
