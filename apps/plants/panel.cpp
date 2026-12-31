#include "panel.hpp"

#include "shared/widgets.hpp"

#include <iterator>

using namespace engine;

static const float usualThickness = LSystem().thickness;
static const float usualLeafSize = LSystem().leafSize;

Panel::Panel(GLFWwindow* window, Design& sharedDesign)
    : menu(window),
      design(sharedDesign)
{
}

bool Panel::drawVariation()
{
    const bool before = design.stochastic;
    widgets::toggle("Stochastic", nullptr, design.stochastic);
    bool changed = design.stochastic != before;
    if (design.stochastic)
    {
        changed = widgets::slider("Vary F", design.variation.length, 0.0f, 0.5f) || changed;
        changed = widgets::slider("Vary angle", design.variation.angle, 0.0f, 30.0f) || changed;
        if (widgets::action("Another one like this", "T"))
        {
            design.varyAgain();
            changed = true;
        }
    }
    return changed;
}

bool Panel::drawPlant(Settings& settings)
{
    bool changed = false;

    widgets::heading("Start from");
    const char* names[] = {"3D plant", "Flat plant", "Forking plant"};
    const int chosen = widgets::presets("start", names);
    if (chosen >= 0)
    {
        const LSystem plants[] = {roundPlant(), flatPlant(), forkingPlant()};
        design.start(plants[chosen], settings);
        changed = true;
    }
    widgets::gap();

    widgets::heading("Random");
    const char* kinds[] = {"Balanced", "Wild"};
    widgets::choice("random", kinds, design.randomKind);
    if (widgets::action("New random plant", nullptr))
    {
        design.makeRandom(settings);
        changed = true;
    }
    widgets::gap();

    bool entered = widgets::field("Axiom", design.axiom);
    widgets::gap();
    widgets::heading("Rules");
    for (std::size_t i = 0; i < design.rules.size(); ++i)
    {
        bool removed = false;
        entered = widgets::rule(std::to_string(i).c_str(), design.rules[i].symbol, design.rules[i].text, removed) || entered;
        if (removed)
        {
            design.rules.erase(design.rules.begin() + static_cast<std::ptrdiff_t>(i));
            break;  // the rest is back in the next frame
        }
    }
    if (widgets::action("Add a rule", nullptr))
    {
        design.rules.push_back({});
    }
    entered = widgets::action("Grow", "Enter", true) || entered;
    if (entered)
    {
        changed = design.enter(settings) || changed;
    }
    widgets::gap();

    changed = widgets::slider("Steps", design.system.steps, 0, 10) || changed;
    if (settings.growth == Growth::Tree && widgets::slider("Length of F", settings.step.units, 0.01f, 10.0f, true))
    {
        settings.step.fit = false;
        changed = true;
    }
    changed = widgets::slider("Angle", design.system.angle, 0.0f, 90.0f) || changed;
    float thickness = design.system.thickness / usualThickness;
    if (widgets::slider("Thickness", thickness, 0.2f, 4.0f, true))
    {
        design.system.thickness = thickness * usualThickness;
        changed = true;
    }
    float leafSize = design.system.leafSize / usualLeafSize;
    if (widgets::slider("Leaf size", leafSize, 0.2f, 4.0f, true))
    {
        design.system.leafSize = leafSize * usualLeafSize;
        changed = true;
    }
    widgets::gap();
    return drawVariation() || changed;
}

bool Panel::draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& message, bool failed)
{
    bool changed = false;
    menu.begin(mouseCaptured);
    if (widgets::beginMenu("Menu", 420.0f))
    {
        widgets::title("plants", drawingTime);

        widgets::heading("Grow", "N");
        const char* growths[] = {"Tree", "Mold"};
        widgets::choice("growth", growths, settings.growth);
        widgets::gap();

        const bool onlyDark = settings.growth == Growth::Mold;
        ImGui::BeginDisabled(onlyDark);
        widgets::heading("Place", "P");
        const char* places[] = {"Lab", "Beach", "Jungle"};
        static_assert(std::size(places) == placeCount);
        const int none = -1;  // the choice for trees is kept, but does not count now
        int place = onlyDark ? none : settings.place;
        if (widgets::choice("place", places, place))
        {
            settings.place = place;
        }
        widgets::gap();

        widgets::heading("Space", "H");
        const char* spaces[] = {"Flat", "Hyperbolic"};
        Space space = onlyDark ? Space::Flat : settings.space;
        if (widgets::choice("space", spaces, space))
        {
            settings.space = space;
        }
        ImGui::EndDisabled();
        widgets::gap();

        changed = drawPlant(settings);
        widgets::note(design.mistake.empty() ? message.c_str() : design.mistake.c_str(), failed || !design.mistake.empty());
        widgets::gap();

        if (widgets::more("Symbols"))
        {
            widgets::note("F  grow forward\nL  a leaf\n+ -  turn left, right\n"
                          "& ^  tilt down, up\n\\ /  roll left, right\n"
                          "|  turn around\n[ ]  start and end a branch\n/(120)  a turn with its own angle");
        }
        widgets::gap();

        if (widgets::beginColumns("switches"))
        {
            widgets::nextCell();
            widgets::toggle("Music", "M", settings.music);
            widgets::nextCell();
            widgets::toggle("Full screen", "F11", settings.fullscreen);
            widgets::nextCell();
            widgets::toggle("Computer", nullptr, settings.showTerminal);
            widgets::endColumns();
        }
        widgets::volume(settings);
        widgets::gap();

        const widgets::Key keys[] = {{"Grow the screen", "G"}, {"Walk", "W A S D"}, {"Jump", "Space"}, {"Run", "Shift"},
                                     {"Hide menu", "Tab"}, {"Quit", "Esc"}};
        widgets::keys(keys);
    }
    widgets::endMenu();
    menu.end();
    return changed;
}
