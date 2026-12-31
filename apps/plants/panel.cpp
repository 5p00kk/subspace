#include "panel.hpp"

#include "shared/widgets.hpp"

#include <iterator>

using namespace engine;

static const float usualThickness = LSystem().thickness;
static const float usualLeafSize = LSystem().leafSize;

Panel::Panel(GLFWwindow* window, const LSystem& start)
    : menu(window)
{
    show(start);
}

const LSystem& Panel::plant() const
{
    return system;
}

void Panel::makeRandom(Settings& settings)
{
    LSystem next = randomPlant(random, randomKind);
    next.thickness = system.thickness;
    next.leafSize = system.leafSize;
    start(next, settings);
}

void Panel::start(const LSystem& newSystem, Settings& settings)
{
    show(newSystem);
    settings.step.fit = true;
}

void Panel::show(const LSystem& newSystem)
{
    system = newSystem;
    system.variation = stochastic ? variation : Variation();
    axiom = system.axiom;
    rules.clear();
    for (const auto& [symbol, text] : system.rules)
    {
        rules.push_back({std::string(1, symbol), text});
    }
    mistake.clear();
}

bool Panel::enter(Settings& settings)
{
    std::map<char, std::string> entered;
    for (const Rule& rule : rules)
    {
        if (rule.symbol.empty() && rule.text.empty())
        {
            continue;
        }
        if (rule.symbol.size() != 1)
        {
            mistake = "A rule needs exactly one symbol in front of the =";
            return false;
        }
        if (!entered.emplace(rule.symbol.front(), rule.text).second)
        {
            mistake = "There are two rules for " + rule.symbol;
            return false;
        }
    }
    mistake.clear();
    system.axiom = axiom;
    system.rules = entered;
    settings.step.fit = true;
    return true;
}

bool Panel::drawVariation()
{
    const bool before = stochastic;
    widgets::toggle("Stochastic", nullptr, stochastic);
    bool changed = stochastic != before;
    if (stochastic)
    {
        changed = widgets::slider("Vary F", variation.length, 0.0f, 0.5f) || changed;
        changed = widgets::slider("Vary angle", variation.angle, 0.0f, 30.0f) || changed;
        if (widgets::action("Another one like this", nullptr))
        {
            ++variation.seed;
            changed = true;
        }
    }
    if (changed)
    {
        system.variation = stochastic ? variation : Variation();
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
        start(plants[chosen], settings);
        changed = true;
    }
    widgets::gap();

    widgets::heading("Random");
    const char* kinds[] = {"Balanced", "Wild"};
    widgets::choice("random", kinds, randomKind);
    if (widgets::action("New random plant", "R"))
    {
        makeRandom(settings);
        changed = true;
    }
    widgets::gap();

    bool entered = widgets::field("Axiom", axiom);
    widgets::gap();
    widgets::heading("Rules");
    for (std::size_t i = 0; i < rules.size(); ++i)
    {
        bool removed = false;
        entered = widgets::rule(std::to_string(i).c_str(), rules[i].symbol, rules[i].text, removed) || entered;
        if (removed)
        {
            rules.erase(rules.begin() + static_cast<std::ptrdiff_t>(i));
            break;  // the rest is back in the next frame
        }
    }
    if (widgets::action("Add a rule", nullptr))
    {
        rules.push_back({});
    }
    entered = widgets::action("Grow", "Enter", true) || entered;
    if (entered)
    {
        changed = enter(settings) || changed;
    }
    widgets::gap();

    changed = widgets::slider("Steps", system.steps, 0, 10) || changed;
    if (settings.growth == Growth::Tree && widgets::slider("Length of F", settings.step.units, 0.01f, 10.0f, true))
    {
        settings.step.fit = false;
        changed = true;
    }
    changed = widgets::slider("Angle", system.angle, 0.0f, 90.0f) || changed;
    float thickness = system.thickness / usualThickness;
    if (widgets::slider("Thickness", thickness, 0.2f, 4.0f, true))
    {
        system.thickness = thickness * usualThickness;
        changed = true;
    }
    float leafSize = system.leafSize / usualLeafSize;
    if (widgets::slider("Leaf size", leafSize, 0.2f, 4.0f, true))
    {
        system.leafSize = leafSize * usualLeafSize;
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

        widgets::heading("Grow", "G");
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
            settings.choosePlace(place);
        }
        widgets::gap();

        widgets::heading("Space", "H");
        const char* spaces[] = {"Flat", "Hyperbolic"};
        Space space = onlyDark ? Space::Flat : settings.space;
        if (widgets::choice("space", spaces, space))
        {
            settings.chooseSpace(space);
        }
        ImGui::EndDisabled();
        widgets::gap();

        changed = drawPlant(settings);
        widgets::note(mistake.empty() ? message.c_str() : mistake.c_str(), failed || !mistake.empty());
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
            widgets::endColumns();
        }
        widgets::volume(settings);
        widgets::gap();

        const widgets::Key keys[] = {{"Walk", "W A S D"}, {"Jump", "Space"}, {"Run", "Shift"},
                                     {"Hide menu", "Tab"}, {"Quit", "Esc"}};
        widgets::keys(keys);
    }
    widgets::endMenu();
    menu.end();
    return changed;
}
