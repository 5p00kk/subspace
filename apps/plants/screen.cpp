#include "screen.hpp"

#include "shared/own_imgui.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>

using namespace engine;
using namespace tube;

Screen::Screen(Photos& album)
    : photos(album)
{
}

GLuint Screen::picture() const
{
    return tube.picture();
}

bool Screen::isTyping() const
{
    return typing;
}

void Screen::onMouseButton(bool down)
{
    tube.onMouseButton(down);
}

void Screen::onText(unsigned int character)
{
    const UseContext use(tube.context());
    ImGui::GetIO().AddInputCharacter(character);
}

void Screen::onKey(int key, bool down, int mods)
{
    const UseContext use(tube.context());
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, (mods & GLFW_MOD_CONTROL) != 0);
    io.AddKeyEvent(ImGuiMod_Shift, (mods & GLFW_MOD_SHIFT) != 0);
    const struct
    {
        int glfw;
        ImGuiKey own;
    } known[] = {{GLFW_KEY_ENTER, ImGuiKey_Enter}, {GLFW_KEY_KP_ENTER, ImGuiKey_KeypadEnter},
                 {GLFW_KEY_ESCAPE, ImGuiKey_Escape}, {GLFW_KEY_BACKSPACE, ImGuiKey_Backspace},
                 {GLFW_KEY_DELETE, ImGuiKey_Delete}, {GLFW_KEY_LEFT, ImGuiKey_LeftArrow},
                 {GLFW_KEY_RIGHT, ImGuiKey_RightArrow}, {GLFW_KEY_UP, ImGuiKey_UpArrow},
                 {GLFW_KEY_DOWN, ImGuiKey_DownArrow}, {GLFW_KEY_HOME, ImGuiKey_Home}, {GLFW_KEY_END, ImGuiKey_End},
                 {GLFW_KEY_A, ImGuiKey_A}, {GLFW_KEY_C, ImGuiKey_C}, {GLFW_KEY_V, ImGuiKey_V},
                 {GLFW_KEY_X, ImGuiKey_X}, {GLFW_KEY_Z, ImGuiKey_Z}};
    for (const auto& entry : known)
    {
        if (entry.glfw == key)
        {
            io.AddKeyEvent(entry.own, down);
        }
    }
}

void Screen::onLockedKey(int key, int mods)
{
    if (key == GLFW_KEY_TAB)
    {
        const int pages = 3;
        openPage(static_cast<Page>((static_cast<int>(page) + ((mods & GLFW_MOD_SHIFT) != 0 ? pages - 1 : 1)) % pages));
        pressed = Key::Wide;
    }
    else if (tube.onKey(key, (mods & GLFW_MOD_SHIFT) != 0))
    {
        pressed = key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER ? Key::Wide : Key::Letter;
    }
}

void Screen::stopTyping()
{
    const UseContext use(tube.context());
    ImGui::SetWindowFocus(nullptr);
    typing = false;
}

void Screen::openPage(Page other)
{
    if (other != page && other == Page::Photos)
    {
        photo = std::max<std::size_t>(photos.plants().size(), 1) - 1;
    }
    page = other;
    sureUntil = 0.0;
}

void Screen::settle()
{
    changed = false;
    again.reset();
}

// Something to type into. True once that is done and something changed.
static bool field(const char* id, std::string& text, float size)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const std::size_t letters = static_cast<std::size_t>(size / letter);
    const std::size_t lines = std::clamp<std::size_t>((text.size() + letters) / letters, 1, 5);
    const ImVec2 area(size, static_cast<float>(lines) * ImGui::GetFontSize() + 2.0f);
    const bool aimed = ImGui::IsMouseHoveringRect(corner, ImVec2(corner.x + area.x, corner.y + area.y));
    const ImGuiID own = ImGui::GetID(id);
    const Focus focus = focusOn(own, corner, ImVec2(corner.x + area.x, corner.y + area.y));
    if (focus.clicked)
    {
        ImGui::SetKeyboardFocusHere();
    }
    bool* active = ImGui::GetStateStorage()->GetBoolRef(own + 1, false);
    if (aimed || *active)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(corner.x - 3.0f, corner.y), ImVec2(corner.x + area.x, corner.y + area.y),
                                                  bright(*active ? 0.09f : 0.05f));
    }
    if (focus.here && !*active)
    {
        ImGui::SetScrollHereY();
        ImGui::GetWindowDrawList()->AddRect(ImVec2(corner.x - 4.0f, corner.y - 1.0f), ImVec2(corner.x + area.x, corner.y + area.y), bright(1.0f), 0.0f, 0, 1.5f);
    }
    const ImGuiInputTextFlags flags = ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_EnterReturnsTrue |
                                      ImGuiInputTextFlags_NoHorizontalScroll | ImGuiInputTextFlags_CallbackCharFilter;
    const auto onlyVisible = [](ImGuiInputTextCallbackData* data)
    {
        return data->EventChar > 32 && data->EventChar < 127 ? 0 : 1;
    };
    // The text is taken over at once, not only after Enter, so that what is seen grows.
    std::string typed = text;
    ImGui::InputTextMultiline(id, &typed, area, flags & ~ImGuiInputTextFlags_EnterReturnsTrue, onlyVisible);
    *active = ImGui::IsItemActive();
    const bool different = typed != text;
    text = typed;
    if (*active && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
    {
        ImGui::SetWindowFocus(nullptr);
    }
    return different;
}

void Screen::drawPlant(Design& design, Settings& settings)
{
    heading("SOURCE");
    const struct
    {
        const char* name;
        bool made;
        RandomKind kind;
    } sources[] = {{"THESE RULES", false, design.randomKind}, {"RANDOM", true, RandomKind::Balanced}, {"WILD", true, RandomKind::Wild}};
    startRow();
    for (const auto& [name, made, kind] : sources)
    {
        if (word(name, surprise == made && design.randomKind == kind, made && kind == RandomKind::Wild))
        {
            surprise = made;
            design.randomKind = kind;
        }
    }

    heading("SHAPE");
    float steps = static_cast<float>(design.system.steps);
    if (slider("STEPS", steps, 0.0f, 10.0f, 1.0f, "%.0f"))
    {
        design.system.steps = static_cast<int>(steps);
        changed = true;
    }
    if (slider("LENGTH OF F", settings.step.units, 0.01f, 10.0f, 0.01f, settings.step.fit ? "AUTO" : "%.2f", true))
    {
        settings.step.fit = false;
        changed = true;
    }
    changed = slider("ANGLE", design.system.angle, 0.0f, 90.0f, 0.5f, "%.1f") || changed;

    heading("SIZE");
    float thickness = design.system.thickness / usualThickness;
    if (slider("THICKNESS", thickness, 0.2f, 4.0f, 0.01f, "%.2f", true))
    {
        design.system.thickness = thickness * usualThickness;
        changed = true;
    }
    float leafSize = design.system.leafSize / usualLeafSize;
    if (slider("LEAVES", leafSize, 0.2f, 4.0f, 0.01f, "%.2f", true))
    {
        design.system.leafSize = leafSize * usualLeafSize;
        changed = true;
    }

    heading("CHANCE");
    float variety = static_cast<float>(design.variety);
    if (slider("VARY", variety, 0.0f, 100.0f, 1.0f, "%.0f"))
    {
        design.variety = static_cast<int>(variety);  // only counts for the next one that varies
    }
}

void Screen::drawRules(Design& design)
{
    const float indent = 4.0f * letter;
    const auto edit = [&](const char* name, std::string& text)
    {
        const ImVec2 start = ImGui::GetCursorScreenPos();
        write(start.x, start.y + 1.0f, dim, name);
        ImGui::SetCursorScreenPos(ImVec2(start.x + indent, start.y));
        if (field(("##" + std::string(name)).c_str(), text, 39.0f * letter))
        {
            surprise = false;
            changed = true;
            design.mistake.clear();
        }
        ImGui::SetCursorScreenPos(ImVec2(start.x, ImGui::GetCursorScreenPos().y + 1.0f));
        ImGui::Dummy(ImVec2(0.0f, 0.0f));  // the part that scrolls ends here
    };
    heading("START");
    edit("", design.axiom);

    // If there are many, this part scrolls.
    heading("RULES");
    const float symbols = contentEnd - 4.0f * row - row - 4.0f;
    ImGui::BeginChild("rules", ImVec2(0.0f, symbols - ImGui::GetCursorScreenPos().y));
    for (std::size_t i = 0; i < design.rules.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        edit((design.rules[i].symbol + " =").c_str(), design.rules[i].text);
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(margin, symbols));
    heading("SYMBOLS");
    const struct
    {
        const char* symbol;
        const char* meaning;
    } meanings[] = {{"F", "FORWARD"}, {"L", "LEAF"}, {"[ ]", "BRANCH"}, {"+ -", "LEFT RIGHT"}, {"& ^", "DOWN UP"}, {"\\ /", "ROLL"}, {"|", "TURN BACK"}, {"/(9)", "BY DEGREES"}};
    const float top = ImGui::GetCursorScreenPos().y;
    for (std::size_t i = 0; i < std::size(meanings); ++i)
    {
        const float x = margin + 23.0f * letter * static_cast<float>(i % 2);
        const float y = top + row * static_cast<float>(i / 2);
        write(x, y, normal, meanings[i].symbol);
        write(x + 6.0f * letter, y, dim, meanings[i].meaning);
    }
}

void Screen::drawContents(Design& design, Settings& settings, const std::string& message, bool failed, bool locked)
{
    const char* const names[] = {"PLANT", "RULES", "PHOTOS"};
    if (const int open = tabs("FLORA-83", names, static_cast<int>(page)); open != static_cast<int>(page))
    {
        openPage(static_cast<Page>(open));
    }
    switch (page)
    {
    case Page::Plant:
        drawPlant(design, settings);
        break;
    case Page::Rules:
        drawRules(design);
        break;
    case Page::Photos:
        drawPhotos(design, settings);
        break;
    }

    const bool asking = ImGui::GetTime() < sureUntil;
    const std::string text = asking                        ? "DELETE IT? ONCE MORE TO CONFIRM"
                             : !photos.mistake().empty()   ? photos.mistake()
                             : !design.mistake.empty()     ? design.mistake
                             : changed                     ? "CHANGED. SNAP TO GROW"
                             : failed                      ? message
                             : again                       ? "FROM A PHOTO. SNAP TO GROW"
                             : !surprise                   ? "READY"
                             : design.randomKind == RandomKind::Wild ? "SNAP FOR A WILD PLANT"
                                                                     : "SNAP FOR A RANDOM PLANT";
    writeStatus(text, typing ? "ENTER DONE" : locked ? "ESC LEAVE" : "F USE");
}

void Screen::drawBoot() const
{
    const double since = boot->seconds;
    const struct
    {
        double when;
        const char* text;
    } lines[] = {{0.04, "FLORA-83"}, {0.10, "64K OK"}, {0.17, "SIGNAL FOUND"}};
    float y = 56.0f;
    for (const auto& [when, text] : lines)
    {
        if (since > when)
        {
            write(28.0f, y, normal, text);
        }
        y += row;
    }

    // The name is typed, as large as it fits.
    const std::string name = upper(boot->place);
    const auto typed = static_cast<std::size_t>(std::clamp((since - 0.24) / 0.018, 0.0, static_cast<double>(name.size())));
    ImFont* font = ImGui::GetFont();
    const float usual = ImGui::GetFontSize();
    const float size = std::min(usual * (width - 56.0f) / ImGui::CalcTextSize(name.c_str()).x, 3.4f * usual);
    const float wide = ImGui::CalcTextSize(name.c_str()).x * size / usual;
    const ImVec2 corner(0.5f * (width - wide), 0.5f * height - 0.5f * size + 8.0f);
    const std::string shown = name.substr(0, typed);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddText(font, size, corner, bright(1.0f), shown.c_str());
    if (since > 0.22 && std::fmod(since, 0.5) < 0.3)
    {
        const float x = corner.x + ImGui::CalcTextSize(shown.c_str()).x * size / usual + 2.0f;
        list->AddRectFilled(ImVec2(x, corner.y + 0.12f * size), ImVec2(x + 0.45f * size, corner.y + 0.92f * size), bright(1.0f));
    }
}

void Screen::drawLoading() const
{
    const float part = static_cast<float>(std::clamp(*loading, 0.0, 1.0));
    const ImVec2 half(55.0f, 3.5f);
    const ImVec2 middle(0.5f * width, 0.5f * height);
    const float left = middle.x - half.x;
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRect(ImVec2(left, middle.y - half.y), ImVec2(middle.x + half.x, middle.y + half.y), bright(dim));
    list->AddRectFilled(ImVec2(left + 2.0f, middle.y - half.y + 2.0f), ImVec2(left + 2.0f + part * (2.0f * half.x - 4.0f), middle.y + half.y - 2.0f), bright(normal));
    const std::string number = std::to_string(static_cast<int>(std::ceil(100.0f * part)));
    write(middle.x - 0.5f * letter * static_cast<float>(number.size()), middle.y + 9.0f, dim, number.c_str());
}

void Screen::drawPhotos(Design& design, Settings& settings)
{
    const std::vector<std::size_t> all = photos.plants();
    if (all.empty())
    {
        write(margin, contentTop, normal, "NO PHOTOS OF PLANTS YET");
        return;
    }
    photo = std::min(photo, all.size() - 1);
    const std::size_t number = all[photo];  // in all photos
    const Photos::Photo& shown = photos.all()[number];
    const PlantRecord& plant = *shown.notes.plant;
    const LSystem& system = plant.system;

    // Which one.
    const std::string place = std::to_string(photo + 1) + "/" + std::to_string(all.size());
    const int last = static_cast<int>(all.size()) - 1;
    const int next = std::clamp(static_cast<int>(photo) + stepper("PHOTO", place.c_str()), 0, last);

    const float top = contentTop + row + 5.0f;
    const float most = 110.0f;  // of its height
    const float left = 0.5f * (width - most * 16.0f / 9.0f);
    const ImVec2 corner(left, top);
    const ImVec2 end(width - left, top + most);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (const GLuint picture = photos.picture(number))
    {
        const float wide = std::min(most * photos.shape(), end.x - corner.x);
        const float high = wide / photos.shape();
        const ImVec2 from(0.5f * (width - wide), corner.y + 0.5f * (most - high));
        list->AddImage(static_cast<ImTextureID>(picture), from, ImVec2(from.x + wide, from.y + high));
    }
    else
    {
        write(left + letter, corner.y + letter, normal, "LOADING");
    }
    list->AddRect(corner, end, bright(dim));

    char text[96];
    std::snprintf(text, sizeof(text), "%s  %s %s", shown.date.c_str(), plant.growth == Growth::Mold ? "dark" : placeNames[plant.place],
                  plant.space == Space::Hyperbolic ? "hyperbolic" : "flat");
    write(margin, end.y + 5.0f, normal, upper(text).c_str());
    std::snprintf(text, sizeof(text), "steps %d  angle %.1f  F %.2f", system.steps, static_cast<double>(system.angle), static_cast<double>(system.step));
    write(margin, end.y + 18.0f, dim, upper(text).c_str());

    // As much of the main rule as fits.
    const auto rule = system.rules.find('X');
    std::string line = rule != system.rules.end() ? "X = " + rule->second : "";
    const std::size_t letters = static_cast<std::size_t>((width - 2.0f * margin) / letter);
    if (line.size() > letters)
    {
        line = line.substr(0, letters - 3) + "...";
    }
    write(margin, end.y + 31.0f, dim, line.c_str());

    // What to do with it.
    ImGui::SetCursorScreenPos(ImVec2(margin - letter, end.y + 48.0f));
    const bool taken = word("USE THIS PLANT");
    const bool asking = ImGui::GetTime() < sureUntil;
    bool gone = false;
    if (word("DELETE", asking, true))
    {
        gone = asking;
        sureUntil = asking ? 0.0 : ImGui::GetTime() + 3.0;
    }

    // Only now, because everything above is about this photo.
    if (taken)
    {
        again = plant;
        design.restore(plant.system, settings);
        changed = surprise = false;
        openPage(Page::Plant);
    }
    else if (gone)
    {
        photos.remove(number);
    }
    else if (next != static_cast<int>(photo))
    {
        photo = static_cast<std::size_t>(next);
        sureUntil = 0.0;
    }
}

void Screen::draw(Design& design, Settings& settings, const std::optional<glm::vec2>& pointer, double seconds,
                  const std::string& message, bool failed, bool locked)
{
    const UseContext use(tube.context());
    tube.useKeyboard(locked && !typing);
    const bool inside = tube.begin(pointer, seconds, paper && !loading);
    const ImGuiIO& io = ImGui::GetIO();
    if (typing && !inside && !locked)
    {
        ImGui::SetWindowFocus(nullptr);
    }
    const auto values = [&]()
    {
        return std::array<float, 6>{static_cast<float>(design.system.steps), settings.step.units, design.system.angle,
                                    design.system.thickness, design.system.leafSize, static_cast<float>(design.variety)};
    };
    const auto before = values();
    if (loading)
    {
        drawLoading();
    }
    else if (boot)
    {
        drawBoot();
    }
    else
    {
        drawContents(design, settings, message, failed, locked);
    }

    // A click is one key. While a slider moves, somebody types very fast.
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsAnyItemHovered())
    {
        pressed = Key::Wide;
        nextPatter = ImGui::GetTime() + 0.12;
    }
    else if (io.MouseDown[0] && values() != before && ImGui::GetTime() >= nextPatter)
    {
        pressed = Key::Light;
        nextPatter = ImGui::GetTime() + 0.065 + 0.03 * std::fmod(7.3 * ImGui::GetTime(), 1.0);  // never quite even
    }
    tube.end();
    typing = io.WantTextInput;
}
