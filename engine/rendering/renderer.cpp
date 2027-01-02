#include "engine/rendering/renderer.hpp"

#include "engine/core/view.hpp"

#include <stdexcept>
#include <utility>

namespace engine
{

static std::vector<std::future<TreeModel>> growTrees(TreeStyle style)
{
    std::vector<std::future<TreeModel>> growing;
    for (int i = 0; i < treeModelCount; ++i)
    {
        growing.push_back(std::async(std::launch::async, growTree, treeSeed(i), style));
    }
    return growing;
}

Renderer::Renderer(Scene newScene)
    : scene(std::move(newScene)),
      ripples(std::async(std::launch::async, makeSandRipples)),
      grains(std::async(std::launch::async, makeSandGrains)),
      dunes(std::async(std::launch::async, makeGroundMap, Look::Pretty)),
      craters(std::async(std::launch::async, makeGroundMap, Look::Moon)),
      mountain(std::async(std::launch::async, makeGroundMap, Look::Mountain)),
      rasterRenderer(scene.boxes, moldPainter, linePainter),
      rayRenderer(scene.boxes),
      hands(moldPainter, linePainter)
{
    if (scene.treeModels.empty())
    {
        healthyTrees.growing = growTrees(TreeStyle::Healthy);
        gloomyTrees.growing = growTrees(TreeStyle::Gloomy);
    }
}

Renderer::~Renderer() = default;

const std::vector<TreeModel>& Renderer::modelsFor(Look look)
{
    if (!scene.treeModels.empty())
    {
        return scene.treeModels;
    }
    UsualTrees& trees = look == Look::Ugly ? gloomyTrees : healthyTrees;
    for (std::future<TreeModel>& model : trees.growing)
    {
        trees.models.push_back(model.get());
    }
    trees.growing.clear();
    return trees.models;
}

void Renderer::setTrees(std::vector<Tree> trees, std::vector<TreeModel> models)
{
    scene.trees = std::move(trees);
    if (!models.empty())
    {
        scene.treeModels = std::move(models);
        ahead.reset();  // it is made of the old ones
    }

    // Made again once a look needs them. Sand, sky and hands stay as they are.
    for (std::unique_ptr<Nature>& nature : natures)
    {
        nature.reset();
    }
    if (ahead)
    {
        natureOf(ahead->look) = std::move(ahead->nature);
    }
    ahead.reset();
}

std::unique_ptr<Nature>& Renderer::natureOf(Look look)
{
    return natures[static_cast<std::size_t>(look)];
}

void Renderer::prepareTrees(std::vector<Tree> trees, std::vector<TreeModel> models, Look look, Space space)
{
    next = Next{std::move(trees), std::move(models), look, space, nullptr};
}

bool Renderer::nextTreesAreReady() const
{
    return next && next->ready;
}

bool Renderer::isPreparingTrees() const
{
    return next && !next->ready;
}

void Renderer::showNextTrees()
{
    if (!next)
    {
        return;
    }
    setTrees(std::move(next->trees), std::move(next->models));
    natureOf(next->look) = std::move(next->nature);
    next.reset();
}

void Renderer::makeGround()
{
    if (!ground)
    {
        ground = std::make_unique<GroundTextures>(ripples.get(), grains.get(), dunes.get(), craters.get(), mountain.get());
    }
}

const Nature& Renderer::natureFor(const RenderSettings& settings, Geometry geometry)
{
    const Look look = settings.look;
    makeGround();

    std::unique_ptr<Nature>& nature = natureOf(look);
    if (!nature)
    {
        std::vector<Tree> trees = scene.trees;
        if (look == Look::Ugly)
        {
            // Dead leaves, all alike: here you are meant to lose your way.
            for (Tree& tree : trees)
            {
                tree.leafColor = glm::vec3(0.055f, 0.048f, 0.045f);
            }
        }
        nature = std::make_unique<Nature>(trees, modelsFor(look), *ground, look);
    }
    nature->showTerminals(settings.showTerminals);
    nature->prepare(geometry);
    nature->setTerminals(terminals);
    nature->setOutage(settings.outage);
    if (look == Look::Moon)
    {
        nature->setSunMap(rasterRenderer.moonLand().sunMap(geometry));
    }
    if (look == Look::Mountain)
    {
        nature->setSunMap(rasterRenderer.mountainLand().sunMap(geometry));
    }
    return *nature;
}

void Renderer::prepare(Look look, std::vector<Tree> trees, Space space)
{
    ahead.reset();
    if (existsIn(look, space) && space != Space::Wind && space != Space::Morph)
    {
        ahead = Next{std::move(trees), {}, look, space, nullptr};
    }
    if (look == Look::Moon)
    {
        rasterRenderer.prepareMoon();
    }
    if (look == Look::Mountain)
    {
        rasterRenderer.prepareMountain();
    }
}

bool Renderer::isPreparing() const
{
    return ahead && !ahead->ready;
}

// One small job in every frame.
void Renderer::prepareABit(Next& wanted, const std::vector<TreeModel>& models, bool showTerminals)
{
    if (!wanted.nature)
    {
        wanted.nature = std::make_unique<Nature>(wanted.trees, models, *ground, wanted.look);
        wanted.nature->showTerminals(showTerminals);
    }
    else if (wanted.nature->prepareABit(geometryOf(wanted.space)))
    {
        wanted.ready = rasterRenderer.prepare(wanted.look, geometryOf(wanted.space));
    }
}

void Renderer::setTerminals(const TerminalState& state)
{
    terminals = state;
}

void Renderer::snapFingers(bool left)
{
    hands.snapFingers(left);
}

void Renderer::reachForPlug()
{
    hands.reachForPlug();
}

void Renderer::raiseCamera(bool up)
{
    hands.raiseCamera(up);
}

bool Renderer::cameraIsUp() const
{
    return hands.cameraIsUp();
}

bool Renderer::cameraIsAway() const
{
    return hands.cameraIsAway();
}

void Renderer::openShutter(bool open)
{
    hands.openShutter(open);
}

void Renderer::moveHands(const Motion& motion, const glm::vec2& look, float seconds)
{
    hands.update(motion, look, seconds);
}

void Renderer::drawHands(const Camera& camera, float dark, int width, int height)
{
    makeGround();
    if (!emptyRoom)
    {
        emptyRoom = std::make_unique<Nature>(std::vector<Tree>(), std::vector<TreeModel>(), *ground, Look::Lab);
    }
    emptyRoom->prepare(camera.geometry());
    emptyRoom->setOutage(dark);
    Hands::Light light;
    light.world = viewInWorld(camera.geometry(), camera.view(), Look::Lab);
    hands.draw(*emptyRoom, Look::Lab, light, width, height);
}

void Renderer::darken(float black, int width, int height)
{
    if (black > 0.0f)
    {
        RenderSettings settings;
        settings.black = black;
        film.darken(settings, width, height);
    }
}

void Renderer::draw(const Camera& camera, const RenderSettings& settings, int width, int height)
{
    const Geometry geometry = camera.geometry();
    if (geometry != geometryOf(settings.space))
    {
        throw std::invalid_argument("this camera does not belong in this space");
    }
    if (!existsIn(settings.look, settings.space))
    {
        throw std::invalid_argument("this look does not exist in this space");
    }

    // The simple look needs no trees, so do not wait for them.
    const Nature* nature = settings.look == Look::Simple ? nullptr : &natureFor(settings, geometry);
    if (settings.look == Look::Jungle)
    {
        if (!cloudBreaks)
        {
            cloudBreaks = std::make_unique<CloudBreaks>();
        }
        const glm::vec3 eyePlace = viewInWorld(geometry, camera.view(), settings.look).eyePlace;
        cloudBreaks->draw(eyePlace);
        natureOf(settings.look)->setBreaks(cloudBreaks->map(), eyePlace);
    }
    if (settings.space == Space::Wind || settings.space == Space::Morph)
    {
        rayRenderer.draw(camera, nature, settings, width, height);
    }
    else
    {
        std::optional<OnlyInArea> part;
        if (settings.area)
        {
            part.emplace(*settings.area);
        }
        rasterRenderer.draw(camera, nature, settings, width, height);
    }

    if (nature != nullptr && (next || isPreparing()))
    {
        if (next)
        {
            prepareABit(*next, next->models, settings.showTerminals);
        }
        else
        {
            prepareABit(*ahead, modelsFor(ahead->look), settings.showTerminals);
        }
        glViewport(0, 0, width, height);
        glEnable(GL_DEPTH_TEST);
    }
    if (settings.warping)
    {
        film.remain(settings, camera, width, height);
    }
    if (nature != nullptr && settings.showHands)
    {
        Hands::Light light;
        light.world = viewInWorld(geometry, camera.view(), settings.look);
        light.moldGlow = settings.moldGlow;
        light.geometry = geometry;
        light.treeShadows = geometry == Geometry::Flat && !isRoom(settings.look);
        hands.draw(*nature, settings.look, light, width, height);
    }
    if (hasFilm(settings.look))
    {
        film.draw(settings.look, width, height);
    }
    if (settings.warping)
    {
        film.warp(settings, width, height);
    }
    if (settings.blackout || settings.black > 0.0f || settings.blackAround > 0.0f)
    {
        film.darken(settings, width, height);
    }
}

} // namespace engine
