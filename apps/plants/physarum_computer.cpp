#include "physarum_computer.hpp"

#include "physarum_presets.hpp"
#include "shared/own_imgui.hpp"

#include <cmath>
#include <cstdio>
#include <string>

using namespace engine;
using namespace tube;

// Many cells need a lot of memory on the graphics card, so there are only these few until the mold grows. Nobody sees them.
static const glm::ivec2 restingSize(64, 40);

// The height that belongs to a width, in the shape of the big screen.
static glm::ivec2 sizeFor(int width)
{
    return {width, static_cast<int>(std::lround(static_cast<float>(width) / PhysarumLab::screenShape))};
}

static glm::ivec2 sizeForMillions(float millions)
{
    return sizeFor(64 * static_cast<int>(std::lround(std::sqrt(1e6f * millions * PhysarumLab::screenShape) / 64.0f)));
}

// A bar for a part of something.
static bool percent(const char* name, float& share, float low, float high, bool even)
{
    float value = 100.0f * share;
    const bool moved = slider(name, value, low, high, 1.0f, "%.0f%%", even);
    if (moved)
    {
        share = value / 100.0f;
    }
    return moved;
}

PhysarumComputer::PhysarumComputer(Physarum& ownMold)
    : mold(ownMold)
{
    choose(0);
}

GLuint PhysarumComputer::picture() const
{
    return tube.picture();
}

MoldColor PhysarumComputer::color() const
{
    MoldColor color = moldColors()[colorNumber].color;
    if (waits())
    {
        color.some = color.most = glm::vec3(0.0f);
    }
    return color;
}

void PhysarumComputer::onMouseButton(bool down)
{
    tube.onMouseButton(down);
}

void PhysarumComputer::restart()
{
    mold.restart(rules, size);
    paused = false;
}

void PhysarumComputer::startOrPause()
{
    if (waits())
    {
        restart();
        return;
    }
    paused = !paused;
}

void PhysarumComputer::switchOff()
{
    stopFilm();
    if (!waits())
    {
        waitForStart();
    }
}

void PhysarumComputer::waitForStart()
{
    mold.restart(rules, restingSize);
    paused = true;
}

void PhysarumComputer::startOrStopFilm()
{
    if (film.isRunning())
    {
        stopFilm();
    }
    else
    {
        film.start(mold);
    }
}

void PhysarumComputer::stopFilm()
{
    if (!film.isRunning())
    {
        return;
    }
    const int length = static_cast<int>(std::lround(film.length()));
    char text[32];
    std::snprintf(text, sizeof(text), "%d:%02d", length / 60, length % 60);
    filmNotes = notes();
    filmNotes.facts.emplace_back("Film", text);
    film.stop();
}

std::optional<PhysarumComputer::Film> PhysarumComputer::takeFilm()
{
    const std::string path = film.takeSaved();
    return path.empty() ? std::nullopt : std::optional(Film{path, filmNotes});
}

Picture PhysarumComputer::photo()
{
    return film.photo(mold, moldColors()[colorNumber].color);
}

PhotoNotes PhysarumComputer::notes() const
{
    const auto number = [](const char* format, float value)
    {
        char text[32];
        std::snprintf(text, sizeof(text), format, static_cast<double>(value));
        return std::string(text);
    };
    PhotoNotes notes;
    notes.facts = {{"Biome", "Slime mold"},
                   {"Kind", preset ? presets()[*preset].name : "OWN RULES"},
                   {"Colour", moldColors()[colorNumber].name},
                   {"Cells", std::to_string(size.x) + " x " + std::to_string(size.y)},
                   {"Steps", std::to_string(mold.age())},
                   {"Sensor angle", number("%.4g\u00b0", rules.sensorAngle)},
                   {"Sensor reach", number("%.3g", rules.sensorReach)},
                   {"Turn", number("%.4g\u00b0", rules.turn)},
                   {"Variety", number("%.3g", rules.variety)},
                   {"Fade", number("%.3g%%", 100.0f * rules.fade)},
                   {"Agents", number("%.3g%%", 100.0f * rules.agents)}};
    return notes;
}

bool PhysarumComputer::waits() const
{
    return paused && mold.age() <= 1;  // the first step is taken at once, so that there is something to see
}

void PhysarumComputer::choose(std::size_t number)
{
    preset = number;
    rules = presets()[number].rules;
    size = sizeFor(presets()[number].width);
    millions = 1e-6f * static_cast<float>(size.x) * static_cast<float>(size.y);
    waitForStart();
}

void PhysarumComputer::onKey(int key, int mods)
{
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    if (key == GLFW_KEY_TAB)
    {
        const int pages = 4;
        openPage(static_cast<Page>((static_cast<int>(page) + (shift ? pages - 1 : 1)) % pages));
    }
    else
    {
        tube.onKey(key, shift);
    }
}

void PhysarumComputer::openPage(Page other)
{
    takeSize();  // the bar may not have come to rest yet
    page = other;
}

// Each size begins anew.
void PhysarumComputer::takeSize()
{
    if (sizeForMillions(millions) != size && page == Page::System && !preset)
    {
        size = sizeForMillions(millions);
        waitForStart();
    }
}

void PhysarumComputer::update(const std::optional<glm::vec2>& pointer, double seconds, bool locked)
{
    draw(pointer, seconds, locked);
    if (!paused)
    {
        const double most = 1e5;  // more than there is time for
        mold.grow(seconds, fast ? most : static_cast<double>(speed), fast ? 0.030 : 0.007);
    }
    film.update(mold, moldColors()[colorNumber].color, seconds);
}

void PhysarumComputer::draw(const std::optional<glm::vec2>& pointer, double seconds, bool locked)
{
    const UseContext use(tube.context());
    tube.useKeyboard(locked);
    tube.begin(pointer, seconds);

    const char* const names[] = {"PRESETS", "AGENTS", "TRAILS", "SYSTEM"};
    if (const int open = tabs("MYXO-85", names, static_cast<int>(page)); open != static_cast<int>(page))
    {
        openPage(static_cast<Page>(open));
    }
    switch (page)
    {
    case Page::Presets:
        drawPresets();
        break;
    case Page::Agents:
        drawAgents();
        break;
    case Page::Trails:
        drawTrails();
        break;
    case Page::System:
        drawSystem();
        break;
    }

    const std::string news = film.news();
    std::string status = waits() ? "READY. SNAP TO GROW" : (paused ? "PAUSED AT STEP " : "GROWING. STEP ") + std::to_string(mold.age());
    if (film.isRunning())
    {
        status = waits() ? "WILL RECORD. SNAP TO GROW" : news + (paused ? ". PAUSED" : ". STEP " + std::to_string(mold.age()));
    }
    else if (!news.empty())
    {
        status = news;
    }
    writeStatus(status, locked ? "ESC LEAVE" : "F USE");
    tube.end();
}

// The same picture as on the wall.
void PhysarumComputer::drawMold(const ImVec2& corner, float high) const
{
    const ImVec2 end(corner.x + high * PhysarumLab::screenShape, corner.y + high);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (!waits())
    {
        list->AddImage(static_cast<ImTextureID>(mold.picture()), corner, end, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    list->AddRect(corner, end, bright(dim));
}

void PhysarumComputer::drawPresets()
{
    // In two columns, beside the mold.
    heading("KIND");
    const float top = ImGui::GetCursorScreenPos().y;
    const std::size_t rows = (presets().size() + 1) / 2;
    const float high = row * static_cast<float>(rows);
    for (std::size_t i = 0; i < presets().size(); ++i)
    {
        ImGui::SetCursorScreenPos(ImVec2(margin - letter + 12.5f * letter * static_cast<float>(i / rows), top + row * static_cast<float>(i % rows)));
        if (word(presets()[i].name, preset == i, true))
        {
            choose(i);
        }
    }
    drawMold(ImVec2(width - margin - high * PhysarumLab::screenShape, top + 3.0f), high - 4.0f);

    ImGui::SetCursorScreenPos(ImVec2(margin, top + high + 6.0f));
    heading("COLOUR");
    const float below = ImGui::GetCursorScreenPos().y;
    for (std::size_t i = 0; i < moldColors().size(); ++i)
    {
        ImGui::SetCursorScreenPos(ImVec2(margin - letter + 12.5f * letter * static_cast<float>(i % 3), below + row * static_cast<float>(i / 3)));
        if (word(moldColors()[i].name, colorNumber == i, true))
        {
            colorNumber = i;
        }
    }
}

void PhysarumComputer::changeRules()
{
    preset.reset();
    mold.change(rules);
    if (paused)
    {
        mold.paint();  // some of them only change how it is shown
    }
}

void PhysarumComputer::drawAgents()
{
    heading("START");
    const char* const starts[] = {"ALL OVER", "SQUARE", "CIRCLE"};
    static_assert(static_cast<int>(PhysarumStart::Everywhere) == 0 && static_cast<int>(PhysarumStart::Square) == 1 && static_cast<int>(PhysarumStart::Circle) == 2);
    int start = static_cast<int>(rules.start);
    if (choice("FROM", starts, start))
    {
        rules.start = static_cast<PhysarumStart>(start);
        preset.reset();
        waitForStart();
    }

    // All of these change the mold while it grows.
    heading("SENSORS");
    bool changed = slider("ANGLE", rules.sensorAngle, 5.0f, 120.0f, 1.0f, "%.0f");
    changed = slider("REACH", rules.sensorReach, 1.0f, 100.0f, 1.0f, "%.0f", true) || changed;
    changed = slider("VARIETY", rules.variety, 1.0f, 10.0f, 0.1f, "%.1f", true) || changed;
    heading("MOVEMENT");
    changed = slider("TURN", rules.turn, 5.0f, 120.0f, 1.0f, "%.0f") || changed;
    changed = slider("STEP LENGTH", rules.speed, 0.5f, 5.0f, 0.1f, "%.1f", true) || changed;
    heading("CROWD");
    changed = percent("AGENTS", rules.agents, 1.0f, 100.0f * Physarum::mostAgents, true) || changed;
    changed = toggle("SHARE CELLS", rules.crowded) || changed;  // many agents in the same one
    if (changed)
    {
        changeRules();
    }
}

void PhysarumComputer::drawTrails()
{
    heading("TRAIL");
    bool changed = percent("FADE", rules.fade, 1.0f, 50.0f, true);
    changed = slider("LOSS", rules.loss, 0.0f, 0.5f, 0.005f, "%.3f") || changed;
    changed = percent("BLUR", rules.blur, 0.0f, 100.0f, false) || changed;

    // Near the end of its bar there is no limit.
    const float unlimited = 90.0f;
    float enough = rules.enough > 0.0f ? rules.enough : unlimited;
    if (slider("ENOUGH", enough, 1.0f, 100.0f, 1.0f, enough < unlimited ? "%.0f" : "OFF", true))
    {
        rules.enough = enough < unlimited ? enough : 0.0f;
        changed = true;
    }
    heading("PICTURE");
    changed = percent("EXPOSURE", rules.exposure, 1.0f, 50.0f, true) || changed;
    changed = slider("CONTRAST", rules.softness, 0.3f, 1.5f, 0.05f, "%.2f") || changed;
    if (changed)
    {
        changeRules();
    }
}

void PhysarumComputer::drawSystem()
{
    // Each size begins anew, so this waits until the bar is released.
    heading("SIZE");
    if (slider("CELLS", millions, 0.3f, 16.0f, 0.1f, "%.1fM", true))
    {
        preset.reset();
    }
    if (isReleased())
    {
        takeSize();
    }
    heading("TIME");
    slider("SPEED", speed, 10.0f, 1000.0f, 1.0f, "%.0f/S", true);
    toggle("FAST", fast);
    heading("FILM");
    bool filming = film.isRunning();
    if (toggle("RECORD", filming))
    {
        startOrStopFilm();
    }
}
