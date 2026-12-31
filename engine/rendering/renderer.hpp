#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/free_camera.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/ground.hpp"
#include "engine/objects/hands.hpp"
#include "engine/objects/nature.hpp"
#include "engine/objects/phone.hpp"
#include "engine/objects/sand_texture.hpp"
#include "engine/rendering/film.hpp"
#include "engine/rendering/raster_renderer.hpp"
#include "engine/rendering/ray_renderer.hpp"
#include "engine/rendering/render_settings.hpp"
#include "engine/rendering/scene.hpp"

#include <future>
#include <memory>
#include <vector>

namespace engine
{

// Draws a scene in any space and any look. This is the class to start with.
//
// Needs a current OpenGL 3.3 core context, for its whole life. Trees and sand are made on
// other threads from the start, but only waited for once a look needs them.
class Renderer
{
public:
    explicit Renderer(Scene scene);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Draws one frame into the window. Tumbling space needs the free camera, all others
    // the ordinary one, whose geometry must be geometryOf(settings.space).
    void draw(const Camera& camera, const RenderSettings& settings, int width, int height);
    void draw(const FreeCamera& camera, const RenderSettings& settings, int width, int height);

    // Changes which trees there are, from the next frame on. Without models of your own, they
    // choose from the same ones as before. The light on the trees is worked out anew, so this
    // is for now and then, not for every frame.
    void setTrees(std::vector<Tree> trees, std::vector<TreeModel> models = {});

    // Call every frame to make the hands move. "look" is how far we turned, in radians.
    void moveHands(const Motion& motion, const glm::vec2& look, float seconds);

private:
    const Nature& natureFor(Look look, Geometry geometry);
    const std::vector<TreeModel>& modelsFor(Look look);
    void drawHands(const RenderSettings& settings, const Hands::Light& light, int width, int height);

    Scene scene;

    // Being made on other threads.
    std::future<SandTexture> ripples;
    std::future<SandTexture> grains;
    std::future<GroundMap> groundMap;
    std::vector<std::future<TreeModel>> healthyTrees;
    std::vector<std::future<TreeModel>> gloomyTrees;

    // The same once they are done. Not used if the scene has its own.
    std::vector<TreeModel> healthyModels;
    std::vector<TreeModel> gloomyModels;

    std::unique_ptr<GroundTextures> ground;
    std::unique_ptr<Nature> prettyNature;
    std::unique_ptr<Nature> uglyNature;
    std::unique_ptr<Nature> labNature;
    std::unique_ptr<Nature> darkNature;
    RasterRenderer rasterRenderer;
    RayRenderer rayRenderer;
    Hands hands;
    Phone phone;
    Film film;
};

} // namespace engine
