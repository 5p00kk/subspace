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
      rasterRenderer(scene.boxes, moldPainter),
      rayRenderer(scene.boxes),
      hands(moldPainter)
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
    }

    // Made again once a look needs them. Sand, sky and hands stay as they are.
    for (std::unique_ptr<Nature>& nature : natures)
    {
        nature.reset();
    }
}

const Nature& Renderer::natureFor(const RenderSettings& settings, Geometry geometry)
{
    const Look look = settings.look;
    if (!ground)
    {
        ground = std::make_unique<GroundTextures>(ripples.get(), grains.get(), dunes.get(), craters.get());
    }

    // The jungle has the same trees in the same light as the pretty look.
    const Look own = look == Look::Jungle ? Look::Pretty : look;
    std::unique_ptr<Nature>& nature = natures[static_cast<std::size_t>(own)];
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
        nature = std::make_unique<Nature>(trees, modelsFor(own), *ground, own);
    }
    nature->showTerminals(settings.showTerminals);
    nature->prepare(geometry);
    nature->setScreen(screen, buttonLight, cableLight);
    nature->setOutage(settings.outage, settings.curtain);
    if (look == Look::Moon)
    {
        nature->setSunMap(rasterRenderer.moonLand().sunMap(geometry));
    }
    return *nature;
}

void Renderer::prepare(Look look)
{
    if (look == Look::Moon)
    {
        rasterRenderer.prepareMoon();
    }
}

void Renderer::setScreen(GLuint picture, float button, float cable)
{
    screen = picture;
    buttonLight = button;
    cableLight = cable;
}

void Renderer::snapFingers(bool left)
{
    hands.snapFingers(left);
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

void Renderer::closeShutter()
{
    hands.closeShutter();
}

void Renderer::moveHands(const Motion& motion, const glm::vec2& look, float seconds)
{
    hands.update(motion, look, seconds);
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
    if (settings.space == Space::Wind || settings.space == Space::Morph)
    {
        rayRenderer.draw(camera, nature, settings, width, height);
    }
    else
    {
        rasterRenderer.draw(camera, nature, settings, width, height);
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
    const float black = settings.blackout ? 1.0f : settings.black;
    if (settings.white > 0.0f || black > 0.0f)
    {
        film.whiten(settings.white, black, width, height);
    }
}

} // namespace engine
