#include "panel.hpp"

#include "engine/objects/phone.hpp"
#include "shared/widgets.hpp"

#include <imgui.h>

#include <cstdio>
#include <iterator>

using namespace engine;

Panel::Panel(GLFWwindow* window)
    : menu(window)
{
}

static void drawWindControls(Settings& settings)
{
    Whirlpool& whirlpool = settings.whirlpool;
    const char* names[] = {"Calm", "Whirlpool", "Drain", "Fountain"};
    const float swirls[] = {0.0f, 0.6f, 0.8f, 0.8f};
    const float pulls[] = {0.0f, 0.0f, 1.4f, -1.4f};
    const int chosen = widgets::presets("wind", names, static_cast<int>(std::size(names)));
    if (chosen >= 0)
    {
        whirlpool.swirl = swirls[chosen];
        whirlpool.pull = pulls[chosen];
    }
    widgets::slider("Swirl", whirlpool.swirl, -3.0f, 3.0f);
    widgets::slider("Pull", whirlpool.pull, -3.0f, 3.0f);
    widgets::slider("Core", whirlpool.core, 0.5f, 4.0f);
    widgets::toggle("Show the wind", nullptr, settings.showWind);
    if (findOneWayRing(whirlpool).outer > 0.0f)
    {
        widgets::note(whirlpool.pull > 0.0f ? "Faster than light: it gets in, but not out."
                                            : "Faster than light: it gets out, but not in.");
    }
}

static void drawMorphControls(Settings& settings)
{
    Morph& morph = settings.morph;
    const char* names[] = {"Sol", "H2 x R", "Hyperbolic"};
    const int chosen = widgets::presets("shape", names, static_cast<int>(std::size(names)));
    if (chosen >= 0)
    {
        morph.shape = static_cast<float>(chosen - 1);
        settings.sweepMorph = false;
    }
    if (widgets::slider("Shape", morph.shape, -1.0f, 1.0f))
    {
        settings.sweepMorph = false;
    }
    widgets::slider("Curvature", morph.strength, 0.0f, 0.4f);
    widgets::toggle("Drift back and forth", nullptr, settings.sweepMorph);
}

static void drawTumbleControls(Settings& settings, const std::string& place)
{
    glm::vec3& moments = settings.moments;
    const char* names[] = {"Round", "Twisted", "Phone", "Extreme"};
    const glm::vec3 shapes[] = {{1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 0.3f}, {0.25f, 1.0f, 1.2f}, {0.4f, 1.0f, 2.5f}};
    const int chosen = widgets::presets("moments", names, static_cast<int>(std::size(names)));
    if (chosen >= 0)
    {
        moments = shapes[chosen];
    }
    widgets::slider("Red axis", moments.x, 0.2f, 4.0f, true);
    widgets::slider("Green axis", moments.y, 0.2f, 4.0f, true);
    widgets::slider("Blue axis", moments.z, 0.2f, 4.0f, true);
    widgets::toggle("Without the bending", nullptr, settings.flatCopy);
    widgets::toggle("Fly straight ahead", "F", settings.flyAhead);
    if (!settings.flatCopy)
    {
        widgets::note(canBeSolid(moments) ? ("You are " + place + ".").c_str()
                                          : "No real object could spin like this.");
    }
}

static void drawQualityControls(Settings& settings)
{
    widgets::toggle("Automatic resolution", nullptr, settings.autoResolution);
    if (!settings.autoResolution)
    {
        widgets::slider("Resolution", settings.resolution, 0.25f, 2.0f);
    }
    widgets::slider("Ray step", settings.stepSize, 0.03f, 0.40f);
}

static void drawMenu(Settings& settings, Panel::Actions& actions, double drawingTime, const std::string& place, bool recording,
                     const std::string& recordingStatus)
{
    const float pause = 13.0f;  // between groups
    const bool tumbling = settings.space == Space::Tumble;

    char speed[48];
    std::snprintf(speed, sizeof(speed), "%.1f ms   %.0f fps", drawingTime,
                  static_cast<double>(ImGui::GetIO().Framerate));
    widgets::heading("subspace", speed);
    widgets::gap(pause);

    widgets::heading("Look", "P");
    const char* looks[] = {"Simple", "Pretty", "Ugly"};
    static_assert(std::size(looks) == looksShown);
    int look = static_cast<int>(settings.look);
    widgets::choice("look", looks, looksShown, look);
    settings.look = static_cast<Look>(look);
    widgets::gap(pause);

    widgets::heading("Space", "G");
    const char* spaces[] = {"Flat", "Hyperbolic", "Wind", "Morphing", "Tumbling"};
    static_assert(std::size(spaces) == spaceCount);
    int space = static_cast<int>(settings.space);
    widgets::choice("space", spaces, spaceCount, space);
    settings.space = static_cast<Space>(space);
    widgets::gap(pause);

    if (settings.space == Space::Wind || settings.space == Space::Morph || tumbling)
    {
        if (settings.space == Space::Wind)
        {
            drawWindControls(settings);
        }
        else if (settings.space == Space::Morph)
        {
            drawMorphControls(settings);
        }
        else
        {
            drawTumbleControls(settings, place);
        }
        if (widgets::more("More"))
        {
            drawQualityControls(settings);
        }
        widgets::gap(pause);
    }

    if (widgets::beginColumns("switches"))
    {
        if (settings.look != Look::Simple)
        {
            widgets::nextCell();
            widgets::toggle("Hands", "H", settings.showHands);
        }
        if (settings.look != Look::Simple && !tumbling)
        {
            widgets::nextCell();
            widgets::toggle("Grid", nullptr, settings.showGrid);
        }
        if (!tumbling)
        {
            widgets::nextCell();
            widgets::toggle("Fly", "V", settings.fly);
        }
        widgets::nextCell();
        widgets::toggle("Full screen", "F11", settings.fullscreen);
        widgets::nextCell();
        widgets::toggle("Music", "M", settings.music);
        widgets::endColumns();
    }
    if (settings.music)
    {
        widgets::slider("Volume", settings.musicVolume, 0.0f, 1.0f);
    }
    widgets::gap(pause);

    actions.record = widgets::action(recording ? "Stop recording" : "Record video", "F9", recording);
    if (!recordingStatus.empty())
    {
        widgets::note(recordingStatus.c_str());
    }
    actions.screenshot = widgets::action("Screenshot", "F12");
    widgets::gap(pause);

    if (widgets::beginColumns("keys"))
    {
        const bool flying = tumbling || settings.fly;
        widgets::nextCell();
        widgets::heading(flying ? "Move" : "Walk", "W A S D");
        widgets::nextCell();
        widgets::heading(flying ? "Up" : "Jump", "Space");
        widgets::nextCell();
        widgets::heading(flying ? "Down" : "Run", "Shift");
        if (tumbling)
        {
            widgets::nextCell();
            widgets::heading("Roll", "Q  E");
        }
        widgets::nextCell();
        widgets::heading("Hide menu", "Tab");
        widgets::nextCell();
        widgets::heading("Quit", "Esc");
        widgets::endColumns();
    }
}

Panel::Actions Panel::draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& place,
                           bool recording, const std::string& recordingStatus)
{
    menu.begin(mouseCaptured);
    Actions actions;
    if (widgets::beginMenu("Menu", 362.0f))
    {
        drawMenu(settings, actions, drawingTime, place, recording, recordingStatus);
    }
    widgets::endMenu();

    menu.end();
    return actions;
}
