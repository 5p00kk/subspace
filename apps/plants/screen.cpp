#include "screen.hpp"

#include "engine/objects/terminal.hpp"
#include "own_imgui.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace engine;

static const float height = 267.0f;
static const float width = 340.0f;  // height times terminalScreenShape
static const int sharpness = 3;     // pixels of the picture for each of these
static const float margin = 15.0f;
static const float letter = 7.0f;   // the font's width
static const float row = 15.0f;
static const float labelWidth = 13.0f * letter;

static bool onPaper = false;  // see Screen::paper

// Only green reaches the screen, and how bright it is. On paper, how dark.
static ImVec4 shade(float part)
{
    return ImVec4(0.0f, onPaper ? 1.0f - std::pow(part, 0.6f) : part, 0.0f, 1.0f);
}

static ImU32 bright(float part)
{
    return ImGui::GetColorU32(shade(part));
}

static const float dim = 0.42f;
static const float normal = 0.80f;

Screen::Screen(Photos& album)
    : photos(album),
      context(makeOwnContext())
{
    const UseContext use(context);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(width, height);
    io.DisplayFramebufferScale = ImVec2(sharpness, sharpness);
    io.Fonts->AddFontDefaultBitmap();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(margin, 11.0f);
    style.WindowBorderSize = 0.0f;
    style.ItemSpacing = ImVec2(0.0f, 0.0f);
    style.FramePadding = ImVec2(0.0f, 1.0f);
    style.ScrollbarSize = 5.0f;
    const ImVec4 nothing(0.0f, 0.0f, 0.0f, 0.0f);
    style.Colors[ImGuiCol_ChildBg] = nothing;
    style.Colors[ImGuiCol_FrameBg] = nothing;
    style.Colors[ImGuiCol_NavCursor] = nothing;
    style.Colors[ImGuiCol_ScrollbarBg] = nothing;
    ImGui_ImplOpenGL3_Init("#version 330 core");

    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width) * sharpness, static_cast<GLsizei>(height) * sharpness,
                 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
    {
        throw std::runtime_error("cannot draw the terminal's screen");
    }
}

Screen::~Screen()
{
    {
        const UseContext use(context);
        ImGui_ImplOpenGL3_Shutdown();
    }
    ImGui::DestroyContext(context);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

GLuint Screen::picture() const
{
    return texture;
}

bool Screen::isTyping() const
{
    return typing;
}

void Screen::onMouseButton(bool down)
{
    const UseContext use(context);
    ImGui::GetIO().AddMouseButtonEvent(0, down);
}

void Screen::onText(unsigned int character)
{
    const UseContext use(context);
    ImGui::GetIO().AddInputCharacter(character);
}

void Screen::onKey(int key, bool down, int mods)
{
    const UseContext use(context);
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

// Text that takes no input, at a place within the line.
static void write(float x, float y, float light, const char* text)
{
    ImGui::GetWindowDrawList()->AddText(ImVec2(x, y), bright(light), text);
}

// What goes on, on the last lines.
static void writeStatus(std::string text, const char* help);

static void line()
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(corner.x, corner.y + 5.0f), ImVec2(width - margin, corner.y + 5.0f), bright(dim), 1.0f);
    ImGui::Dummy(ImVec2(1.0f, 11.0f));
}

static void label(const char* text)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    write(corner.x, corner.y + 1.0f, dim, text);
    ImGui::SetCursorScreenPos(ImVec2(corner.x + labelWidth, corner.y));
}

// A word to click. It is dark on light if it is chosen, or if we look at it.
static bool word(const char* text, bool chosen = false, bool last = false)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float size = ImGui::CalcTextSize(text).x + 2.0f * letter;
    const bool clicked = ImGui::InvisibleButton(text, ImVec2(size, row));
    const bool aimed = ImGui::IsItemHovered();
    if (chosen || aimed)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(corner, ImVec2(corner.x + size, corner.y + row - 1.0f), bright(chosen ? 0.5f : 0.22f));
    }
    write(corner.x + letter, corner.y + 1.0f, chosen ? 0.0f : normal, text);
    if (!last)
    {
        ImGui::SameLine(0.0f, letter);
    }
    return clicked;
}

// A bar of blocks to drag. "even" makes equal steps multiply the value.
static bool slider(const char* name, float& value, float low, float high, float step, const char* format, bool even = false)
{
    label(name);
    const int blocks = 29;
    const float block = 6.0f;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(name, ImVec2(blocks * block, row));
    const bool held = ImGui::IsItemActive();
    bool moved = false;
    if (held)
    {
        const float part = std::clamp((ImGui::GetIO().MousePos.x - corner.x) / (blocks * block), 0.0f, 1.0f);
        const float wanted = even ? low * std::pow(high / low, part) : low + part * (high - low);
        const float rounded = std::clamp(std::round(wanted / step) * step, low, high);
        moved = rounded != value;
        value = rounded;
    }
    const float part = std::clamp(even ? std::log(value / low) / std::log(high / low) : (value - low) / (high - low), 0.0f, 1.0f);
    const float light = held ? 1.0f : ImGui::IsItemHovered() ? 0.9f : 0.62f;
    const int filled = static_cast<int>(std::lround(part * blocks));
    for (int i = 0; i < blocks; ++i)
    {
        const float x = corner.x + block * static_cast<float>(i);
        const float top = i < filled ? 2.0f : 6.0f;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, corner.y + top), ImVec2(x + block - 2.0f, corner.y + row - 1.0f - top),
                                                  bright(i < filled ? light : 0.22f));
    }
    char number[32];
    std::snprintf(number, sizeof(number), format, static_cast<double>(value));
    write(corner.x + blocks * block + letter, corner.y + 1.0f, held ? 1.0f : normal, number);
    return moved;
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
    bool* active = ImGui::GetStateStorage()->GetBoolRef(own + 1, false);
    if (aimed || *active)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(corner.x - 3.0f, corner.y), ImVec2(corner.x + area.x, corner.y + area.y),
                                                  bright(*active ? 0.09f : 0.05f));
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

void Screen::drawContents(Design& design, Settings& settings, const std::string& message, bool failed)
{
    const ImVec2 top = ImGui::GetCursorScreenPos();
    write(top.x, top.y, 1.0f, "FLORA-83");
    if (!photos.all().empty())
    {
        const std::string name = "PHOTOS " + std::to_string(photos.all().size());
        ImGui::SetCursorScreenPos(ImVec2(width - margin - ImGui::CalcTextSize(name.c_str()).x - 2.0f * letter, top.y - 2.0f));
        if (word(name.c_str(), false, true))
        {
            onPhotos = true;
            photo = photos.all().size() - 1;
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
    writeStatus(text, "LMB GROW  RMB VARY");
}

static std::string upper(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

static void writeStatus(std::string text, const char* help)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    text = "> " + upper(text) + (std::fmod(ImGui::GetTime(), 1.0) < 0.5 ? "_" : "");
    write(corner.x, corner.y, 1.0f, text.c_str());
    write(corner.x, corner.y + 1.2f * row, dim, help);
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
    const std::vector<Photos::Photo>& all = photos.all();
    photo = std::min(photo, all.size() - 1);
    const Photos::Photo& shown = all[photo];
    const LSystem& system = shown.plant.system;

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
        again = shown.plant;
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
    const std::string number = std::to_string(photo + 1) + "/" + std::to_string(all.size());
    write(width - margin - ImGui::CalcTextSize(number.c_str()).x, top.y - 1.0f, normal, number.c_str());

    const float most = 148.0f;  // of its height
    const float left = 0.5f * (width - most * 16.0f / 9.0f);
    const ImVec2 corner(left, top.y + 1.2f * row);
    const ImVec2 end(width - left, corner.y + most);
    ImDrawList* list = ImGui::GetWindowDrawList();
    if (const GLuint picture = photos.picture(photo))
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
    std::snprintf(text, sizeof(text), "%s  %s %s", shown.date.c_str(), shown.plant.growth == Growth::Mold ? "dark" : placeNames[shown.plant.place],
                  shown.plant.space == Space::Hyperbolic ? "hyperbolic" : "flat");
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
        photos.remove(photo);
        onPhotos = !photos.all().empty();
    }
}

void Screen::draw(Design& design, Settings& settings, const std::optional<glm::vec2>& pointer, double seconds,
                  const std::string& message, bool failed)
{
    const UseContext use(context);
    ImGuiIO& io = ImGui::GetIO();
    onPaper = paper && !loading;
    ImGuiStyle& style = ImGui::GetStyle();
    style.Colors[ImGuiCol_WindowBg] = shade(0.0f);
    style.Colors[ImGuiCol_Text] = shade(normal);
    style.Colors[ImGuiCol_InputTextCursor] = shade(1.0f);
    style.Colors[ImGuiCol_TextSelectedBg] = shade(onPaper ? 0.15f : 0.35f);
    style.Colors[ImGuiCol_ScrollbarGrab] = shade(0.3f);
    io.DeltaTime = std::max(static_cast<float>(seconds), 1e-4f);

    // Looking away ends typing, so that the keys let us walk again. A slider that is held
    // follows our eyes even beyond the edge.
    const bool inside = pointer && pointer->x > 0.0f && pointer->x < 1.0f && pointer->y > 0.0f && pointer->y < 1.0f;
    const bool follow = pointer && (inside || io.MouseDown[0]);
    const ImVec2 place = follow ? ImVec2(pointer->x * width, pointer->y * height) : ImVec2(-FLT_MAX, -FLT_MAX);
    io.AddMousePosEvent(place.x, place.y);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    if (typing && !inside)
    {
        ImGui::SetWindowFocus(nullptr);
    }
    const auto values = [&]()
    {
        return std::array<float, 6>{static_cast<float>(design.system.steps), settings.step.units, design.system.angle,
                                    design.system.thickness, design.system.leafSize, static_cast<float>(design.variety)};
    };
    const auto before = values();
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("terminal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_NoNav);
    if (loading)
    {
        drawLoading();
    }
    else if (boot)
    {
        drawBoot();
    }
    else if (onPhotos && !photos.all().empty())
    {
        drawPhotos();
    }
    else
    {
        drawContents(design, settings, message, failed);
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
    ImGui::End();
    if (inside)
    {
        // A small cross where we look.
        ImDrawList* lines = ImGui::GetForegroundDrawList();
        for (const ImVec2 way : {ImVec2(1.0f, 0.0f), ImVec2(-1.0f, 0.0f), ImVec2(0.0f, 1.0f), ImVec2(0.0f, -1.0f)})
        {
            lines->AddLine(ImVec2(place.x + 2.5f * way.x, place.y + 2.5f * way.y), ImVec2(place.x + 7.0f * way.x, place.y + 7.0f * way.y),
                           bright(1.0f), 1.5f);
        }
    }
    ImGui::Render();
    typing = io.WantTextInput;

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGenerateMipmap(GL_TEXTURE_2D);
}
