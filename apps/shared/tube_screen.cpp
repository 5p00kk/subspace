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

bool TubeScreen::begin(const std::optional<glm::vec2>& pointer, double seconds, bool paper)
{
    onPaper = paper;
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

bool word(const char* text, bool chosen, bool last)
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

bool slider(const char* name, float& value, float low, float high, float step, const char* format, bool even)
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

std::string upper(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

void writeStatus(std::string text, const char* help)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    text = "> " + upper(text) + (std::fmod(ImGui::GetTime(), 1.0) < 0.5 ? "_" : "");
    write(corner.x, corner.y, 1.0f, text.c_str());
    write(corner.x, corner.y + 1.2f * row, dim, help);
}

} // namespace tube
