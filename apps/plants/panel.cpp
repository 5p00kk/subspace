#include "panel.hpp"

#include "shared/widgets.hpp"

#include <iterator>
#include <span>

using namespace engine;

Panel::Panel(GLFWwindow* window, Design& sharedDesign)
    : menu(window),
      design(sharedDesign)
{
}

bool Panel::drawVariation()
{
    // Shows at once on a plant that already varies.
    const bool changed = widgets::slider("Vary", design.variety, 0, 100);
    if (widgets::action("Another one like this", nullptr))
    {
        design.varyAgain();
        return true;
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
    entered = widgets::action("Grow", nullptr, true) || entered;
    if (entered && design.enter(settings))
    {
        design.followRules();
        changed = true;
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

bool Panel::drawWorld(Settings& settings, const std::string& message, bool failed)
{
    widgets::heading("Lab");
    const char* rooms[] = {"Corridor", "L-systems", "Physarum"};
    // Nobody leaves while space is curved.
    ImGui::BeginDisabled(settings.room == Room::Plants && settings.space != Space::Flat);
    widgets::choice("room", rooms, settings.room);
    ImGui::EndDisabled();
    widgets::gap();

    widgets::heading("Grow");
    const char* growths[] = {"Tree", "Mold"};
    widgets::choice("growth", growths, settings.growth);
    widgets::gap();

    const bool onlyDark = settings.growth == Growth::Mold;
    ImGui::BeginDisabled(onlyDark);
    widgets::heading("Place");
    const int none = -1;  // the choice for trees is kept, but does not count now
    int place = onlyDark ? none : settings.place;
    const std::span<const char* const> names(placeNames);
    const int inFirstRow = 2;  // the names are long
    int placeBelow = place - inFirstRow;
    if (widgets::choice("place", names.first(inFirstRow), place))
    {
        settings.place = place;
    }
    else if (widgets::choice("place below", names.subspan(inFirstRow), placeBelow))
    {
        settings.place = placeBelow + inFirstRow;
    }
    widgets::gap();

    const bool onlyFlat = onlyDark || !existsIn(placeLooks[settings.place], Space::Hyperbolic);
    ImGui::BeginDisabled(onlyFlat);
    widgets::heading("Space");
    const char* spaces[] = {"Flat", "Hyperbolic"};
    Space space = onlyFlat ? Space::Flat : settings.space;
    if (widgets::choice("space", spaces, space))
    {
        settings.space = space;
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    widgets::gap();

    const bool changed = drawPlant(settings);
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
        widgets::toggle("Music", nullptr, settings.music);
        widgets::nextCell();
        widgets::toggle("Full screen", "F11", settings.fullscreen);
        widgets::nextCell();
        widgets::toggle("Computer", nullptr, settings.showTerminal);
        widgets::endColumns();
    }
    widgets::volume(settings);
    widgets::gap();

    const widgets::Key keys[] = {{"Grow", "LMB"}, {"Vary", "RMB"}, {"Change space", "LMB + RMB"}, {"Photo", "Wheel button"}, {"Use a screen", "F"}, {"Leave it", "Esc"}, {"Walk", "W A S D"},
                                 {"Hide computer", "C"}, {"Next tab", "Tab"}, {"Hide menu", "F12"}, {"Quit", "Esc"}};
    widgets::keys(keys);
    return changed;
}

void Panel::nextTab()
{
    tab = (tab + 1) % 2;
}

bool Panel::draw(Settings& settings, bool mouseCaptured, double drawingTime, const std::string& message, bool failed)
{
    bool changed = false;
    menu.begin(mouseCaptured);
    if (widgets::beginMenu("Menu", 420.0f))
    {
        widgets::title("plants", drawingTime);

        const char* tabs[] = {"World", "Comfort"};
        widgets::choice("tab", tabs, tab);
        widgets::gap();
        if (tab == 0)
        {
            changed = drawWorld(settings, message, failed);
        }
        else
        {
            drawComfort(settings.comfort, false);  // nobody jumps here
        }
    }
    widgets::endMenu();
    menu.end();
    return changed;
}
