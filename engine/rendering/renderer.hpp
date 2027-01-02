#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/look.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/ground_textures.hpp"
#include "engine/objects/hands.hpp"
#include "engine/objects/line_painter.hpp"
#include "engine/objects/mold_painter.hpp"
#include "engine/objects/nature.hpp"
#include "engine/rendering/cloud_breaks.hpp"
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

    // For a look that we are about to go to, with these trees but the same models. It is made ready bit by bit over the next
    // frames, while the old one is still shown, and setTrees() without models then takes what is there.
    void prepare(Look look, std::vector<Tree> trees, Space space);
    bool isPreparing() const;  // still at it

    // Changes which trees there are, from the next frame on. Without models of your own, they
    // choose from the same ones as before. The light on the trees is worked out anew, so this
    // is for now and then, not for every frame.
    void setTrees(std::vector<Tree> trees, std::vector<TreeModel> models = {});

    // The same for a change that we see coming: these trees are made ready over the next frames, for
    // one look and space, while the old ones are still shown. Call showNextTrees() for the change. If
    // they are not ready by then, that takes as long as setTrees().
    void prepareTrees(std::vector<Tree> trees, std::vector<TreeModel> models, Look look, Space space);
    void showNextTrees();
    bool nextTreesAreReady() const;  // so that it takes no time
    bool isPreparingTrees() const;  // there are some, but not ready yet

    // See terminal.hpp. The picture on the screens stays yours.
    void setTerminals(const TerminalState& state);

    // Snaps the fingers of one hand. The click comes Hands::timeToClick seconds later.
    void snapFingers(bool left = false);

    // Our right hand pulls out a plug in the middle of the view, see Hands.
    void reachForPlug();

    // The hand as a camera, see Hands.
    void raiseCamera(bool up);
    bool cameraIsUp() const;
    bool cameraIsAway() const;
    void openShutter(bool open);

    // Call every frame to make the hands move. "look" is how far we turned, in radians.
    void moveHands(const Motion& motion, const glm::vec2& look, float seconds);

    // Only the hands, over a room that something else has drawn. They look as in the lab, but "dark", from 0 to 1, takes
    // the light away.
    void drawHands(const Camera& camera, float dark, int width, int height);

    // Takes light away from all that was drawn, from 0 to 1.
    void darken(float black, int width, int height);

private:
    const Nature& natureFor(const RenderSettings& settings, Geometry geometry);

    Scene scene;
    TerminalState terminals;

    // Being made on other threads.
    std::future<SandTexture> ripples;
    std::future<SandTexture> grains;
    std::future<GroundMap> dunes;
    std::future<GroundMap> craters;
    std::future<GroundMap> mountain;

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
    std::unique_ptr<Nature> emptyRoom;  // for the light on hands that are drawn alone
    void makeGround();

    // See prepareTrees().
    struct Next
    {
        std::vector<Tree> trees;
        std::vector<TreeModel> models;
        Look look = Look::Simple;
        Space space = Space::Flat;
        std::unique_ptr<Nature> nature;
        bool ready = false;
    };
    std::optional<Next> next;
    std::optional<Next> ahead;  // see prepare(). It has no models of its own
    void prepareABit(Next& wanted, const std::vector<TreeModel>& models, bool showTerminals);
    MoldPainter moldPainter;
    LinePainter linePainter;
    RasterRenderer rasterRenderer;
    RayRenderer rayRenderer;
    Hands hands;
    Film film;
    std::unique_ptr<CloudBreaks> cloudBreaks;  // made once the jungle needs them
};

} // namespace engine
