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
        const int pages = 3;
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
    if (sizeForMillions(millions) != size && page == Page::Rules && !preset)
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

    const ImVec2 top = ImGui::GetCursorScreenPos();
    write(top.x, top.y, 1.0f, "MYXO-85");
    ImGui::SetCursorScreenPos(ImVec2(width - margin - 24.0f * letter, top.y - 2.0f));
    const struct
    {
        const char* name;
        Page page;
    } pages[] = {{"PRESETS", Page::Presets}, {"RULES", Page::Rules}, {"MORE", Page::More}};
    for (const auto& [name, other] : pages)
    {
        if (pageName(name, page == other, other == Page::More))
        {
            openPage(other);
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + row));
    line();
    switch (page)
    {
    case Page::Presets:
        drawPresets();
        break;
    case Page::Rules:
        drawRules();
        break;
    case Page::More:
        drawMore();
        break;
    }

    ImGui::SetCursorScreenPos(ImVec2(margin, height - 1.3f * row - 12.0f));
    line();
    const std::string news = film.news();
    std::string status = waits() ? "READY. LOOK UP AND CLICK TO GROW" : (paused ? "PAUSED AT STEP " : "GROWING. STEP ") + std::to_string(mold.age());
    if (film.isRunning())
    {
        status = waits() ? "WILL RECORD. LOOK UP AND CLICK TO GROW" : news + (paused ? ". PAUSED" : ". STEP " + std::to_string(mold.age()));
    }
    else if (!news.empty())
    {
        status = news;
    }
    writeStatus(status, "");
    tube.end();
}

// The same picture as on the wall.
void PhysarumComputer::drawMold(float high) const
{
    const ImVec2 from = ImGui::GetCursorScreenPos();
    const ImVec2 to(from.x + high * PhysarumLab::screenShape, from.y + high);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (!waits())
    {
        list->AddImage(static_cast<ImTextureID>(mold.picture()), from, to, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    list->AddRect(from, to, bright(dim));
}

void PhysarumComputer::drawGrowthButtons()
{
    if (word("RESTART"))
    {
        restart();
    }
    if (word(!paused ? "PAUSE" : waits() ? "GROW" : "GO ON", paused))
    {
        startOrPause();
    }
    if (word("FAST", fast, true))
    {
        fast = !fast;
    }
}

void PhysarumComputer::drawFilmButton()
{
    if (word(film.isRunning() ? "STOP FILM" : "RECORD", film.isRunning(), true))
    {
        startOrStopFilm();
    }
}

void PhysarumComputer::drawPresets()
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float high = 7.0f * row;
    drawMold(high);
    const float left = corner.x + high * PhysarumLab::screenShape + 2.0f * letter;
    for (std::size_t i = 0; i < presets().size(); ++i)
    {
        ImGui::SetCursorScreenPos(ImVec2(left, corner.y + row * static_cast<float>(i)));
        if (word(presets()[i].name, preset == i, true))
        {
            choose(i);
        }
    }

    // In rows of three, below the picture.
    for (std::size_t i = 0; i < moldColors().size(); ++i)
    {
        const auto column = static_cast<float>(i % 3);
        const auto below = static_cast<float>(i / 3);
        ImGui::SetCursorScreenPos(ImVec2(corner.x + 8.5f * letter * column, corner.y + high + 7.0f + row * below));
        if (word(moldColors()[i].name, colorNumber == i, true))
        {
            colorNumber = i;
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(corner.x, corner.y + high + 12.0f + 2.0f * row));
    drawGrowthButtons();
    ImGui::SetCursorScreenPos(ImVec2(width - margin - 11.0f * letter, corner.y + high + 12.0f + 2.0f * row));
    drawFilmButton();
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

void PhysarumComputer::drawRules()
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float high = 3.0f * row;
    drawMold(high);
    const float left = corner.x + high * PhysarumLab::screenShape + letter;
    const auto goTo = [&](int number)
    {
        ImGui::SetCursorScreenPos(ImVec2(left, corner.y + row * static_cast<float>(number)));
    };
    const struct
    {
        const char* name;
        PhysarumStart start;
    } starts[] = {{"ALL OVER", PhysarumStart::Everywhere}, {"SQUARE", PhysarumStart::Square}, {"CIRCLE", PhysarumStart::Circle}};
    goTo(0);
    for (const auto& [name, start] : starts)
    {
        if (word(name, rules.start == start, start == PhysarumStart::Circle))
        {
            rules.start = start;
            preset.reset();
            waitForStart();
        }
    }
    goTo(1);
    drawGrowthButtons();
    bool changed = false;
    goTo(2);
    if (word("SHARE CELLS", rules.crowded))  // many agents in the same one
    {
        rules.crowded = !rules.crowded;
        changed = true;
    }
    drawFilmButton();
    ImGui::SetCursorScreenPos(ImVec2(margin, corner.y + high));
    line();

    // Each size begins anew, so this waits until the bar is released.
    if (slider("CELLS", millions, 0.3f, 16.0f, 0.1f, "%.1fM", true))
    {
        preset.reset();
    }
    if (isReleased())
    {
        takeSize();
    }

    // All others change the mold while it grows.
    changed = slider("SENSOR ANGLE", rules.sensorAngle, 5.0f, 120.0f, 1.0f, "%.0f") || changed;
    changed = slider("SENSOR REACH", rules.sensorReach, 1.0f, 100.0f, 1.0f, "%.0f", true) || changed;
    changed = slider("VARIETY", rules.variety, 1.0f, 10.0f, 0.1f, "%.1f", true) || changed;
    changed = slider("TURN", rules.turn, 5.0f, 120.0f, 1.0f, "%.0f") || changed;
    changed = percent("FADE", rules.fade, 1.0f, 50.0f, true) || changed;
    changed = percent("AGENTS", rules.agents, 1.0f, 100.0f * Physarum::mostAgents, true) || changed;
    slider("SPEED", speed, 10.0f, 1000.0f, 1.0f, "%.0f/S", true);
    if (changed)
    {
        changeRules();
    }
}

void PhysarumComputer::drawMore()
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float high = 3.0f * row;
    drawMold(high);
    const float left = corner.x + high * PhysarumLab::screenShape + letter;
    write(left + letter, corner.y + 1.0f, dim, preset ? presets()[*preset].name : "OWN RULES");
    ImGui::SetCursorScreenPos(ImVec2(left, corner.y + row));
    drawGrowthButtons();
    ImGui::SetCursorScreenPos(ImVec2(left, corner.y + 2.0f * row));
    drawFilmButton();
    ImGui::SetCursorScreenPos(ImVec2(margin, corner.y + high));
    line();

    bool changed = percent("BLUR", rules.blur, 0.0f, 100.0f, false);

    // Near the end of its bar there is no limit.
    const float unlimited = 90.0f;
    float enough = rules.enough > 0.0f ? rules.enough : unlimited;
    if (slider("ENOUGH", enough, 1.0f, 100.0f, 1.0f, enough < unlimited ? "%.0f" : "OFF", true))
    {
        rules.enough = enough < unlimited ? enough : 0.0f;
        changed = true;
    }
    changed = slider("LOSS", rules.loss, 0.0f, 0.5f, 0.005f, "%.3f") || changed;
    changed = slider("STEP LENGTH", rules.speed, 0.5f, 5.0f, 0.1f, "%.1f", true) || changed;
    changed = percent("EXPOSURE", rules.exposure, 1.0f, 50.0f, true) || changed;
    changed = slider("CONTRAST", rules.softness, 0.3f, 1.5f, 0.05f, "%.2f") || changed;
    if (changed)
    {
        changeRules();
    }
}
