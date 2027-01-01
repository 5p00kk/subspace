#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/look.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/ground_textures.hpp"
#include "engine/objects/hands.hpp"
#include "engine/objects/mold_painter.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/film.hpp"
#include "engine/rendering/raster_renderer.hpp"
#include "engine/rendering/ray_renderer.hpp"
#include "engine/rendering/render_settings.hpp"
#include "engine/rendering/scene.hpp"

#include <array>
#include <future>
#include <memory>
#include <optional>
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

    // Draws one frame into the window. The camera's geometry must be
    // geometryOf(settings.space).
    void draw(const Camera& camera, const RenderSettings& settings, int width, int height);

    // Some looks take seconds to make when they are first used. This begins early, in the background.
    void prepare(Look look);

    // Changes which trees there are, from the next frame on. Without models of your own, they
    // choose from the same ones as before. The light on the trees is worked out anew, so this
    // is for now and then, not for every frame.
    void setTrees(std::vector<Tree> trees, std::vector<TreeModel> models = {});

    // The same for a change that we see coming: these trees are made ready over the next frames, for
    // one look and space, while the old ones are still shown. Call showNextTrees() for the change. If
    // they are not ready by then, that takes as long as setTrees().
    void prepareTrees(std::vector<Tree> trees, std::vector<TreeModel> models, Look look, Space space);
    void showNextTrees();

    // The picture on the screens of terminals, see terminal.hpp. Stays yours; it needs mipmaps.
    // They are switched off if it is 0.
    // "button" is how brightly their violet buttons shine, from 0 to 1, and "cable" the same for
    // the cables at their backs.
    void setScreen(GLuint picture, float button = 0.0f, float cable = 0.0f);

    // Snaps the fingers of one hand. The click comes Hands::timeToClick seconds later.
    void snapFingers(bool left = false);

    // The camera made of leaves, see Hands.
    void raiseCamera(bool up);
    bool cameraIsUp() const;
    bool cameraIsAway() const;
    void closeShutter();

    // Call every frame to make the hands move. "look" is how far we turned, in radians.
    void moveHands(const Motion& motion, const glm::vec2& look, float seconds);

private:
    const Nature& natureFor(const RenderSettings& settings, Geometry geometry);

    Scene scene;
    GLuint screen = 0;
    float buttonLight = 0.0f;
    float cableLight = 0.0f;

    // Being made on other threads.
    std::future<SandTexture> ripples;
    std::future<SandTexture> grains;
    std::future<GroundMap> dunes;
    std::future<GroundMap> craters;

    // The usual trees, unless the scene has its own.
    struct UsualTrees
    {
        std::vector<std::future<TreeModel>> growing;  // on other threads
        std::vector<TreeModel> models;                // once they are done
    };
    UsualTrees healthyTrees;
    UsualTrees gloomyTrees;
    const std::vector<TreeModel>& modelsFor(Look look);

    std::unique_ptr<GroundTextures> ground;
    std::array<std::unique_ptr<Nature>, lookCount> natures;  // made once a look needs them
    std::unique_ptr<Nature>& natureOf(Look look);

    // See prepareTrees().
    struct Next
    {
        std::vector<Tree> trees;
        std::vector<TreeModel> models;
        Look look = Look::Simple;
        Space space = Space::Flat;
        std::unique_ptr<Nature> nature;
    };
    std::optional<Next> next;
    MoldPainter moldPainter;
    RasterRenderer rasterRenderer;
    RayRenderer rayRenderer;
    Hands hands;
    Film film;
};

} // namespace engine
