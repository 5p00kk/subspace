#include "shared/tube_screen.hpp"

#include "shared/own_imgui.hpp"

#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace tube;

static const int sharpness = 3;  // pixels of the picture for each of these
static const float labelWidth = 13.0f * letter;

static TubeScreen::Keyboard* keys = nullptr;  // the same for this one
static bool onPaper = false;  // of the screen that is being drawn, see TubeScreen::begin()

static ImVec4 shade(float part)
{
    return ImVec4(0.0f, onPaper ? 1.0f - std::pow(part, 0.6f) : part, 0.0f, 1.0f);
}

TubeScreen::TubeScreen()
    : ownContext(makeOwnContext())
{
    const UseContext use(ownContext);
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

TubeScreen::~TubeScreen()
{
    {
        const UseContext use(ownContext);
        ImGui_ImplOpenGL3_Shutdown();
    }
    ImGui::DestroyContext(ownContext);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

GLuint TubeScreen::picture() const
{
    return texture;
}

ImGuiContext* TubeScreen::context() const
{
    return ownContext;
}

void TubeScreen::onMouseButton(bool down)
{
    const UseContext use(ownContext);
    ImGui::GetIO().AddMouseButtonEvent(0, down);
}

void TubeScreen::useKeyboard(bool wanted)
{
    keyboard.on = wanted;
    if (!wanted)
    {
        keyboard.waiting.clear();
    }
}

bool TubeScreen::onKey(int key, bool large)
{
    for (const int known : {GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_ENTER, GLFW_KEY_KP_ENTER})
    {
        if (key == known)
        {
            keyboard.waiting.push_back({key, large});
            return true;
        }
    }
    return false;
}

// The nearest item in the direction of an arrow, or the same one again if there is none.
static ImGuiID nextItem(const std::vector<TubeScreen::Keyboard::Item>& items, const TubeScreen::Keyboard::Item& from, int key)
{
    const bool upright = key == GLFW_KEY_UP || key == GLFW_KEY_DOWN;
    const float sign = key == GLFW_KEY_UP || key == GLFW_KEY_LEFT ? -1.0f : 1.0f;
    ImGuiID nearest = from.id;
    float shortest = FLT_MAX;
    for (const auto& item : items)
    {
        const float apartX = std::max({item.low.x - from.high.x, from.low.x - item.high.x, 0.0f});
        const float right = 0.5f * (item.low.x + item.high.x - from.low.x - from.high.x);
        const float down = 0.5f * (item.low.y + item.high.y - from.low.y - from.high.y);
        const float ahead = sign * (upright ? down : right);
        if (ahead < 4.0f || (!upright && std::abs(down) > 0.5f * row))  // sideways never leads to another row
        {
            continue;
        }

        // Straight on comes first, and among those in a row below each other the one that starts at the same place.
        const float away = upright ? 4.0f * ahead + 2.0f * apartX + 0.02f * std::abs(item.low.x - from.low.x) : ahead;
        if (away < shortest)
        {
            shortest = away;
            nearest = item.id;
        }
    }
    return nearest;
}

void TubeScreen::readKeys()
{
    keyboard.before.swap(keyboard.items);
    keyboard.items.clear();
    keyboard.enter = false;
    keyboard.steps = 0;
    if (!keyboard.on || keyboard.before.empty())
    {
        return;
    }
    const auto find = [&]()
    {
        return std::find_if(keyboard.before.begin(), keyboard.before.end(), [&](const Keyboard::Item& item) { return item.id == keyboard.chosen; });
    };
    if (find() == keyboard.before.end())
    {
        keyboard.chosen = keyboard.before.front().id;
    }
    for (const auto& [key, large] : keyboard.waiting)
    {
        const Keyboard::Item item = *find();
        if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)
        {
            keyboard.enter = true;
        }
        else if (item.bar && (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT))
        {
            keyboard.steps += (key == GLFW_KEY_LEFT ? -1 : 1) * (large ? 10 : 1);
        }
        else
        {
            keyboard.chosen = nextItem(keyboard.before, item, key);
        }
    }
    keyboard.waiting.clear();
}

bool TubeScreen::begin(const std::optional<glm::vec2>& pointer, double seconds, bool paper)
{
    onPaper = paper;
    keys = &keyboard;
    readKeys();
    ImGuiStyle& style = ImGui::GetStyle();
    style.Colors[ImGuiCol_WindowBg] = shade(0.0f);
    style.Colors[ImGuiCol_Text] = shade(normal);
    style.Colors[ImGuiCol_InputTextCursor] = shade(1.0f);
    style.Colors[ImGuiCol_TextSelectedBg] = shade(onPaper ? 0.15f : 0.35f);
    style.Colors[ImGuiCol_ScrollbarGrab] = shade(0.3f);
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = std::max(static_cast<float>(seconds), 1e-4f);

    // A slider that is held follows our eyes even beyond the edge.
    inside = pointer && pointer->x > 0.0f && pointer->x < 1.0f && pointer->y > 0.0f && pointer->y < 1.0f;
    const bool follow = pointer && (inside || io.MouseDown[0]);
    place = follow ? glm::vec2(pointer->x * width, pointer->y * height) : glm::vec2(-FLT_MAX);
    io.AddMousePosEvent(place.x, place.y);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("terminal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                          ImGuiWindowFlags_NoNav);
    return inside;
}

void TubeScreen::end()
{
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

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGenerateMipmap(GL_TEXTURE_2D);
}

namespace tube
{

ImU32 bright(float part)
{
    return ImGui::GetColorU32(shade(part));
}

void write(float x, float y, float light, const char* text)
{
    ImGui::GetWindowDrawList()->AddText(ImVec2(x, y), bright(light), text);
}

void line()
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(corner.x, corner.y + 5.0f), ImVec2(width - margin, corner.y + 5.0f), bright(dim), 1.0f);
    ImGui::Dummy(ImVec2(1.0f, 11.0f));
}

void label(const char* text)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    write(corner.x, corner.y + 1.0f, dim, text);
    ImGui::SetCursorScreenPos(ImVec2(corner.x + labelWidth, corner.y));
}

Focus focusOn(ImGuiID id, const ImVec2& low, const ImVec2& high, bool bar)
{
    keys->items.push_back({id, low, high, bar});
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsMouseHoveringRect(low, high))
    {
        keys->chosen = id;
    }
    const bool here = keys->on && keys->chosen == id;
    return {here, here && keys->enter};
}

static bool drawWord(const char* text, bool chosen, bool last, bool byKeys)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float size = ImGui::CalcTextSize(text).x + 2.0f * letter;
    const ImVec2 end(corner.x + size, corner.y + row - 1.0f);
    const bool clicked = ImGui::InvisibleButton(text, ImVec2(size, row));
    const bool aimed = ImGui::IsItemHovered();
    const Focus focus = byKeys ? focusOn(ImGui::GetItemID(), corner, end) : Focus();
    if (chosen || aimed)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(corner, end, bright(chosen ? 0.5f : 0.22f));
    }
    if (focus.here)
    {
        ImGui::GetWindowDrawList()->AddRect(ImVec2(corner.x - 1.0f, corner.y - 1.0f), ImVec2(end.x + 1.0f, end.y + 1.0f), bright(1.0f), 0.0f, 0, 1.5f);
    }
    write(corner.x + letter, corner.y + 1.0f, chosen ? 0.0f : normal, text);
    if (!last)
    {
        ImGui::SameLine(0.0f, letter);
    }
    return clicked || focus.clicked;
}

bool word(const char* text, bool chosen, bool last)
{
    return drawWord(text, chosen, last, true);
}

void startRow()
{
    ImGui::SetCursorScreenPos(ImVec2(margin - letter, ImGui::GetCursorScreenPos().y));
}

int tabs(const char* computer, std::span<const char* const> names, int open)
{
    const ImVec2 top = ImGui::GetCursorScreenPos();
    write(margin, top.y, 1.0f, computer);
    float wide = -letter;
    for (const char* name : names)
    {
        wide += ImGui::CalcTextSize(name).x + 3.0f * letter;
    }
    ImGui::SetCursorScreenPos(ImVec2(width - margin - wide + letter, top.y - 1.0f));
    int next = open;
    ImGui::PushID("tabs");  // something on the page may have the same name
    for (int i = 0; i < static_cast<int>(names.size()); ++i)
    {
        // The arrows pass them by, as there is another key for these.
        if (drawWord(names[static_cast<std::size_t>(i)], open == i, i + 1 == static_cast<int>(names.size()), false))
        {
            next = i;
        }
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(margin, top.y + row));
    line();
    ImGui::SetCursorScreenPos(ImVec2(margin, contentTop));
    return next;
}

void heading(const char* text)
{
    const float y = ImGui::GetCursorScreenPos().y + (ImGui::GetCursorScreenPos().y > contentTop + 1.0f ? 4.0f : 0.0f);
    write(margin, y, dim, text);
    const float start = margin + ImGui::CalcTextSize(text).x + letter;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(start, y + 7.0f), ImVec2(width - margin, y + 7.0f), bright(0.20f), 1.0f);
    ImGui::SetCursorScreenPos(ImVec2(margin, y + row));
}

bool choice(const char* name, std::span<const char* const> words, int& chosen)
{
    ImGui::PushID(name);
    const float y = ImGui::GetCursorScreenPos().y;
    label(name);
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x - letter, y));
    const int before = chosen;
    for (int i = 0; i < static_cast<int>(words.size()); ++i)
    {
        if (word(words[static_cast<std::size_t>(i)], before == i, i + 1 == static_cast<int>(words.size())))
        {
            chosen = i;
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(margin, y + row));
    ImGui::PopID();
    return chosen != before;
}

bool toggle(const char* name, bool& on)
{
    const char* const words[] = {"OFF", "ON"};
    int chosen = on ? 1 : 0;
    const bool changed = choice(name, words, chosen);
    on = chosen == 1;
    return changed;
}

int stepper(const char* name, const char* text)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    write(corner.x, corner.y + 1.0f, dim, name);
    ImGui::SetCursorScreenPos(ImVec2(corner.x + ImGui::CalcTextSize(name).x, corner.y));
    int steps = drawWord("<", false, false, false) ? -1 : 0;
    const float middle = ImGui::GetCursorScreenPos().x - letter;
    write(middle, corner.y + 1.0f, normal, text);
    ImGui::SetCursorScreenPos(ImVec2(middle + ImGui::CalcTextSize(text).x, corner.y));
    steps += drawWord(">", false, true, false) ? 1 : 0;
    const ImVec2 end(ImGui::GetItemRectMax().x, corner.y + row - 1.0f);
    const Focus focus = focusOn(ImGui::GetID(name), corner, end, true);
    if (focus.here)
    {
        ImGui::GetWindowDrawList()->AddRect(ImVec2(corner.x - 3.0f, corner.y - 1.0f), ImVec2(end.x + 1.0f, end.y + 1.0f), bright(1.0f), 0.0f, 0, 1.5f);
        steps += keys->steps;
    }
    return steps;
}

// Keys move a bar by one step, or by a fiftieth of the value if that is more and equal steps multiply it.
static float moveByKeys(float value, int steps, float low, float high, float step, bool even)
{
    for (int i = 0; i < std::abs(steps); ++i)
    {
        const float size = even ? std::max(step, std::round(0.02f * value / step) * step) : step;
        value = std::clamp(std::round((value + (steps < 0 ? -size : size)) / step) * step, low, high);
    }
    return value;
}

bool slider(const char* name, float& value, float low, float high, float step, const char* format, bool even)
{
    const ImVec2 start = ImGui::GetCursorScreenPos();
    label(name);
    const int blocks = 29;
    const float block = 6.0f;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(name, ImVec2(blocks * block, row));
    const Focus focus = focusOn(ImGui::GetItemID(), start, ImVec2(corner.x + blocks * block, corner.y + row - 1.0f), true);
    const bool held = ImGui::IsItemActive();
    bool moved = false;
    if (focus.here)
    {
        // A mark before its name, which is as bright as the bar.
        write(start.x - 8.0f, start.y + 1.0f, 1.0f, ">");
        write(start.x, start.y + 1.0f, 1.0f, name);
    }
    if (focus.here && keys->steps != 0)
    {
        const float wanted = moveByKeys(value, keys->steps, low, high, step, even);
        moved = wanted != value;
        value = wanted;
        keys->moved = ImGui::GetItemID();
        keys->movedAt = ImGui::GetTime();
    }
    if (held)
    {
        const float part = std::clamp((ImGui::GetIO().MousePos.x - corner.x) / (blocks * block), 0.0f, 1.0f);
        const float wanted = even ? low * std::pow(high / low, part) : low + part * (high - low);
        const float rounded = std::clamp(std::round(wanted / step) * step, low, high);
        moved = rounded != value;
        value = rounded;
    }
    const float part = std::clamp(even ? std::log(value / low) / std::log(high / low) : (value - low) / (high - low), 0.0f, 1.0f);
    const float light = held || focus.here ? 1.0f : ImGui::IsItemHovered() ? 0.9f : 0.62f;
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
    write(corner.x + blocks * block + letter, corner.y + 1.0f, held || focus.here ? 1.0f : normal, number);
    return moved;
}

bool isReleased()
{
    const double pause = 0.7;  // seconds
    const bool settled = keys->moved != 0 && keys->moved == ImGui::GetItemID() && ImGui::GetTime() - keys->movedAt > pause;
    if (settled)
    {
        keys->moved = 0;
    }
    return settled || ImGui::IsItemDeactivated();
}

std::string upper(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

void writeStatus(std::string text, const char* key)
{
    ImGui::SetCursorScreenPos(ImVec2(margin, contentEnd));
    line();
    const float y = ImGui::GetCursorScreenPos().y;
    text = "> " + upper(text);
    const float end = margin + ImGui::CalcTextSize(text.c_str()).x;
    const float start = width - margin - ImGui::CalcTextSize(key).x;
    write(margin, y, 1.0f, (text + (std::fmod(ImGui::GetTime(), 1.0) < 0.5 ? "_" : "")).c_str());
    if (end + 2.0f * letter < start)
    {
        write(start, y, dim, key);
    }
}

} // namespace tube
