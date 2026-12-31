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
      groundMap(std::async(std::launch::async, makeGroundMap)),
      rasterRenderer(scene.boxes),
      rayRenderer(scene.boxes)
{
    if (scene.treeModels.empty())
    {
        healthyTrees = growTrees(TreeStyle::Healthy);
        gloomyTrees = growTrees(TreeStyle::Gloomy);
    }
}

Renderer::~Renderer() = default;

const std::vector<TreeModel>& Renderer::modelsFor(Look look)
{
    if (!scene.treeModels.empty())
    {
        return scene.treeModels;
    }
    std::vector<std::future<TreeModel>>& growing = look == Look::Ugly ? gloomyTrees : healthyTrees;
    std::vector<TreeModel>& models = look == Look::Ugly ? gloomyModels : healthyModels;
    for (std::future<TreeModel>& model : growing)
    {
        models.push_back(model.get());
    }
    growing.clear();
    return models;
}

void Renderer::setTrees(std::vector<Tree> trees, std::vector<TreeModel> models)
{
    scene.trees = std::move(trees);
    if (!models.empty())
    {
        scene.treeModels = std::move(models);
    }

    // Made again once a look needs them. Sand, sky and hands stay as they are.
    prettyNature.reset();
    uglyNature.reset();
    labNature.reset();
    darkNature.reset();
}

const Nature& Renderer::natureFor(Look look, Geometry geometry)
{
    if (!ground)
    {
        ground = std::make_unique<GroundTextures>(ripples.get(), grains.get(), groundMap.get());
    }
    if (look == Look::Ugly)
    {
        if (!uglyNature)
        {
            // Dead leaves, all alike: here you are meant to lose your way.
            std::vector<Tree> trees = scene.trees;
            for (Tree& tree : trees)
            {
                tree.leafColor = glm::vec3(0.055f, 0.048f, 0.045f);
            }
            uglyNature = std::make_unique<Nature>(trees, modelsFor(look), *ground);
        }
        uglyNature->prepare(geometry);
        return *uglyNature;
    }
    if (look == Look::Lab || look == Look::Dark)
    {
        // These have a level floor, and light from above.
        std::unique_ptr<Nature>& nature = look == Look::Lab ? labNature : darkNature;
        if (!nature)
        {
            nature = std::make_unique<Nature>(scene.trees, modelsFor(look), *ground, look);
        }
        nature->prepare(geometry);
        return *nature;
    }
    if (!prettyNature)
    {
        prettyNature = std::make_unique<Nature>(scene.trees, modelsFor(look), *ground);
    }
    prettyNature->prepare(geometry);
    return *prettyNature;
}

void Renderer::moveHands(const Motion& motion, const glm::vec2& look, float seconds)
{
    hands.update(motion, look, seconds);
}

void Renderer::draw(const Camera& camera, const RenderSettings& settings, int width, int height)
{
    if (settings.space == Space::Tumble || camera.geometry() != geometryOf(settings.space))
    {
        throw std::invalid_argument("this camera does not belong in this space");
    }

    if ((settings.look == Look::Lab || settings.look == Look::Dark) && settings.space != Space::Flat)
    {
        throw std::invalid_argument("the lab and the dark only exist in flat space");
    }

    // The simple look needs no trees, so do not wait for them.
    const Nature* nature = settings.look == Look::Simple ? nullptr : &natureFor(settings.look, camera.geometry());
    if (settings.space == Space::Wind || settings.space == Space::Morph)
    {
        rayRenderer.drawFloorSpace(camera, nature, settings, width, height);
    }
    else
    {
        rasterRenderer.draw(camera, nature, settings, width, height);
    }

    const bool hyperbolic = settings.space == Space::Hyperbolic;
    const glm::dmat4 view = camera.view();
    const glm::dvec4 sun(glm::dvec3(lightDirection(settings.look)), hyperbolic ? 1.0 : 0.0);
    Hands::Light light;
    light.worldFromCamera = glm::mat4(inverseMovement(camera.geometry(), view));
    light.cameraSun = glm::vec3(glm::normalize(glm::dvec3(view * sun)));
    light.cameraUp = glm::vec3(glm::normalize(glm::dvec3(view * glm::dvec4(0.0, 1.0, 0.0, 0.0))));
    light.moldGlow = settings.moldGlow;
    light.treeShadows = !hyperbolic && settings.look != Look::Lab && settings.look != Look::Dark;
    drawHands(settings, light, width, height);

    if (settings.look == Look::Ugly || settings.look == Look::Jungle)
    {
        film.draw(settings.look, width, height);
    }
}

void Renderer::draw(const FreeCamera& camera, const RenderSettings& settings, int width, int height)
{
    if (settings.space != Space::Tumble)
    {
        throw std::invalid_argument("the free camera belongs in tumbling space");
    }
    rayRenderer.drawTumbleSpace(camera, settings, width, height);

    Hands::Light light;
    light.cameraSun = glm::normalize(glm::vec3(-0.45f, 0.75f, 0.45f));
    drawHands(settings, light, width, height);
    if (!settings.flatCopy)
    {
        phone.draw(camera.place(), settings.moments, width, height);
    }
    if (settings.look == Look::Ugly || settings.look == Look::Jungle)
    {
        film.draw(settings.look, width, height);
    }
}

void Renderer::drawHands(const RenderSettings& settings, const Hands::Light& light, int width, int height)
{
    if (settings.look != Look::Simple && settings.showHands)
    {
        hands.draw(natureFor(settings.look, Geometry::Flat), settings.look, light, width, height);
    }
}

} // namespace engine
