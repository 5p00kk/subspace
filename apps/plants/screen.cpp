#include "screen.hpp"

#include "shared/own_imgui.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>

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
        turnPage();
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

void Screen::turnPage()
{
    const std::size_t count = photos.plants().size();
    onPhotos = !onPhotos && count > 0;
    photo = onPhotos ? count - 1 : 0;
    sureUntil = 0.0;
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
        ImGui::GetWindowDrawList()->AddRect(ImVec2(corner.x - 4.0f, corner.y - 1.0f), ImVec2(corner.x + area.x, corner.y + area.y), bright(1.0f), 0.0f, 0, 1.5f);
    }
    const ImGuiInputTextFlags flags = ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_EnterReturnsTrue |
                                      ImGuiInputTextFlags_NoHorizontalScroll | ImGuiInputTextFlags_CallbackCharFilter;
    const auto onlyVisible = [](ImGuiInputTextCallbackData* data)
    {
        return data->EventChar > 32 && data->EventChar < 127 ? 0 : 1;
    };
    // The text is taken over at once, not only after Enter, so that G grows what is seen.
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

void Screen::drawContents(Design& design, Settings& settings, const std::string& message, bool failed, bool locked)
{
    const ImVec2 top = ImGui::GetCursorScreenPos();
    write(top.x, top.y, 1.0f, "FLORA-83");
    if (const std::size_t count = photos.plants().size(); count > 0)
    {
        const std::string name = "PHOTOS " + std::to_string(count);
        ImGui::SetCursorScreenPos(ImVec2(width - margin - ImGui::CalcTextSize(name.c_str()).x - 2.0f * letter, top.y - 2.0f));
        if (pageName(name.c_str(), false, true))
        {
            turnPage();
        }
        ImGui::SetCursorScreenPos(top);
    }
    ImGui::Dummy(ImVec2(1.0f, row));
    line();

    label("GROW");
    if (word("THIS RULE", !surprise))
    {
        surprise = false;
    }
    if (word("RANDOM", surprise && design.randomKind == RandomKind::Balanced))
    {
        surprise = true;
        design.randomKind = RandomKind::Balanced;
    }
    if (word("WILD", surprise && design.randomKind == RandomKind::Wild, true))
    {
        surprise = true;
        design.randomKind = RandomKind::Wild;
    }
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
    float thickness = design.system.thickness / usualThickness;
    if (slider("THICKNESS", thickness, 0.2f, 4.0f, 0.01f, "%.2f", true))
    {
        design.system.thickness = thickness * usualThickness;
        changed = true;
    }
    float leafSize = design.system.leafSize / usualLeafSize;
    if (slider("LEAF SIZE", leafSize, 0.2f, 4.0f, 0.01f, "%.2f", true))
    {
        design.system.leafSize = leafSize * usualLeafSize;
        changed = true;
    }
    float variety = static_cast<float>(design.variety);
    if (slider("VARY", variety, 0.0f, 100.0f, 1.0f, "%.0f"))
    {
        design.variety = static_cast<int>(variety);  // only counts for the next one that varies
    }
    line();

    // Only the rule that shapes the plant. The menu has the others.
    const float below = 2.5f * row + 12.0f;
    ImGui::BeginChild("rule", ImVec2(0.0f, height - below - ImGui::GetCursorScreenPos().y));
    const auto isMain = [](const Design::Rule& rule)
    {
        return rule.symbol == "X";
    };
    auto rule = std::find_if(design.rules.begin(), design.rules.end(), isMain);
    if (rule == design.rules.end())
    {
        rule = design.rules.insert(rule, {"X", ""});
    }
    const ImVec2 start = ImGui::GetCursorScreenPos();
    write(start.x, start.y + 1.0f, dim, "X =");
    ImGui::SetCursorScreenPos(ImVec2(start.x + 4.0f * letter, start.y));
    if (field("##rule", rule->text, 40.0f * letter))
    {
        surprise = false;
        changed = true;
        design.mistake.clear();
    }
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(margin, height - below));
    line();
    std::string text = !design.mistake.empty() ? design.mistake
                       : changed               ? "CHANGED. LMB TO GROW IT"
                       : failed                ? message
                       : surprise              ? design.randomKind == RandomKind::Wild ? "LMB FOR A WILD PLANT" : "LMB FOR A RANDOM PLANT"
                                               : "READY";
    writeStatus(text, typing ? "ENTER DONE  ESC LEAVE" : !locked ? "LMB GROW  RMB VARY  F KEYBOARD" : photos.plants().empty() ? "ESC LEAVE" : "TAB PHOTOS  ESC LEAVE");
}

void Screen::drawBoot() const
{
    const double since = boot->seconds;
    const struct
    {
        double when;
        const char* text;
    } lines[] = {{0.08, "FLORA-83"}, {0.18, "64K OK"}, {0.30, "SIGNAL FOUND"}};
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
    const auto typed = static_cast<std::size_t>(std::clamp((since - 0.45) / 0.028, 0.0, static_cast<double>(name.size())));
    ImFont* font = ImGui::GetFont();
    const float usual = ImGui::GetFontSize();
    const float size = std::min(usual * (width - 56.0f) / ImGui::CalcTextSize(name.c_str()).x, 3.4f * usual);
    const float wide = ImGui::CalcTextSize(name.c_str()).x * size / usual;
    const ImVec2 corner(0.5f * (width - wide), 0.5f * height - 0.5f * size + 8.0f);
    const std::string shown = name.substr(0, typed);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddText(font, size, corner, bright(1.0f), shown.c_str());
    if (since > 0.42 && std::fmod(since, 0.5) < 0.3)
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

void Screen::drawPhotos()
{
    const std::vector<std::size_t> all = photos.plants();
    photo = std::min(photo, all.size() - 1);
    const std::size_t number = all[photo];  // in all photos
    const Photos::Photo& shown = photos.all()[number];
    const PlantRecord& plant = *shown.notes.plant;
    const LSystem& system = plant.system;

    // Which one, and where to go from here.
    const ImVec2 top = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(top.x - letter, top.y - 2.0f));
    if (word("<") && photo > 0)
    {
        --photo;
        sureUntil = 0.0;
    }
    if (word(">") && photo + 1 < all.size())
    {
        ++photo;
        sureUntil = 0.0;
    }
    if (word("GROW THIS"))
    {
        again = plant;
        onPhotos = false;
    }
    bool gone = false;
    const bool asking = ImGui::GetTime() < sureUntil;
    if (word(asking ? "SURE? " : "DELETE"))
    {
        gone = asking;
        sureUntil = asking ? 0.0 : ImGui::GetTime() + 3.0;
    }
    if (word("BACK"))
    {
        onPhotos = false;
        sureUntil = 0.0;
    }
    const std::string place = std::to_string(photo + 1) + "/" + std::to_string(all.size());
    write(width - margin - ImGui::CalcTextSize(place.c_str()).x, top.y - 1.0f, normal, place.c_str());

    const float most = 148.0f;  // of its height
    const float left = 0.5f * (width - most * 16.0f / 9.0f);
    const ImVec2 corner(left, top.y + 1.2f * row);
    const ImVec2 end(width - left, corner.y + most);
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
        write(left + letter, corner.y + letter, normal, upper(photos.mistake().empty() ? "LOADING" : photos.mistake()).c_str());
    }
    list->AddRect(corner, end, bright(dim));

    char text[96];
    float y = end.y + 5.0f;
    const auto next = [&](float light)
    {
        write(top.x, y, light, upper(text).c_str());
        y += 13.0f;
    };
    std::snprintf(text, sizeof(text), "%s  %s %s", shown.date.c_str(), plant.growth == Growth::Mold ? "dark" : placeNames[plant.place],
                  plant.space == Space::Hyperbolic ? "hyperbolic" : "flat");
    next(normal);
    std::snprintf(text, sizeof(text), "steps %d  angle %.1f  F %.2f", system.steps, static_cast<double>(system.angle), static_cast<double>(system.step));
    next(normal);
    std::snprintf(text, sizeof(text), "thickness %.2f  leaf %.2f  vary %d", static_cast<double>(system.thickness / usualThickness),
                  static_cast<double>(system.leafSize / usualLeafSize), varietyOf(system.variation));
    next(normal);

    // As much of the main rule as fits.
    const auto rule = system.rules.find('X');
    std::string line = rule != system.rules.end() ? "X = " + rule->second : "";
    const std::size_t letters = static_cast<std::size_t>((width - 2.0f * margin) / letter);
    if (line.size() > letters)
    {
        line = line.substr(0, letters - 3) + "...";
    }
    const bool failed = !photos.mistake().empty();
    write(top.x, y, asking || failed ? 1.0f : dim,
          asking ? "> CLICK AGAIN TO DELETE IT FOR GOOD" : failed ? upper(photos.mistake()).c_str() : line.c_str());

    // Only now, because everything above is about this photo.
    if (gone)
    {
        photos.remove(number);
        onPhotos = !photos.plants().empty();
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
    else if (onPhotos && !photos.plants().empty())
    {
        drawPhotos();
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
