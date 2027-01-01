#include "panel.hpp"

#include "shared/widgets.hpp"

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
    const int chosen = widgets::presets("wind", names);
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
    const int chosen = widgets::presets("shape", names);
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

static void drawQualityControls(Settings& settings)
{
    widgets::toggle("Automatic resolution", nullptr, settings.autoResolution);
    if (!settings.autoResolution)
    {
        widgets::slider("Resolution", settings.resolution, 0.25f, 2.0f);
    }
    widgets::slider("Ray step", settings.stepSize, 0.03f, 0.40f);
}

static void drawMenu(Settings& settings, Panel::Actions& actions, bool recording,
                     const std::string& recordingStatus)
{
    widgets::heading("Look", "P");
    const char* looks[] = {"Simple", "Pretty", "Ugly"};
    static_assert(std::size(looks) == looksShown);
    widgets::choice("look", looks, settings.look);
    widgets::gap();

    widgets::heading("Space", "G");
    const char* spaces[] = {"Flat", "Hyperbolic", "Wind", "Morphing"};
    static_assert(std::size(spaces) == spaceCount);
    widgets::choice("space", spaces, settings.space);
    widgets::gap();

    if (settings.space == Space::Wind || settings.space == Space::Morph)
    {
        if (settings.space == Space::Wind)
        {
            drawWindControls(settings);
        }
        else
        {
            drawMorphControls(settings);
        }
        if (widgets::more("More"))
        {
            drawQualityControls(settings);
        }
        widgets::gap();
    }

    if (widgets::beginColumns("switches"))
    {
        if (settings.look != Look::Simple)
        {
            widgets::nextCell();
            widgets::toggle("Hands", "H", settings.showHands);
            widgets::nextCell();
            widgets::toggle("Grid", nullptr, settings.showGrid);
        }
        widgets::nextCell();
        widgets::toggle("Fly", "V", settings.fly);
        widgets::nextCell();
        widgets::toggle("Full screen", "F11", settings.fullscreen);
        widgets::nextCell();
        widgets::toggle("Music", "M", settings.music);
        widgets::endColumns();
    }
    widgets::volume(settings);
    widgets::gap();

    actions.record = widgets::action(recording ? "Stop recording" : "Record video", "F9", recording);
    if (!recordingStatus.empty())
    {
        widgets::note(recordingStatus.c_str());
    }
    actions.screenshot = widgets::action("Screenshot", "F12");
    widgets::gap();

    const widgets::Key keys[] = {{settings.fly ? "Move" : "Walk", "W A S D"},
                                 {settings.fly ? "Up" : "Jump", "Space"},
                                 {settings.fly ? "Down" : "Run", "Shift"},
                                 {"Hide menu", "Tab"},
                                 {"Quit", "Esc"}};
    widgets::keys(keys);
}

Panel::Actions Panel::draw(Settings& settings, bool mouseCaptured, double drawingTime, bool recording,
                           const std::string& recordingStatus)
{
    menu.begin(mouseCaptured);
    Actions actions;
    if (widgets::beginMenu("Menu", 362.0f))
    {
        widgets::title("hyperspace", drawingTime);
        const char* tabs[] = {"World", "Comfort"};
        widgets::choice("tab", tabs, tab);
        widgets::gap();
        if (tab == 0)
        {
            drawMenu(settings, actions, recording, recordingStatus);
        }
        else
        {
            drawComfort(settings.comfort, true);
        }
    }
    widgets::endMenu();

    menu.end();
    return actions;
}
