#pragma once

#include "engine/core/gl.hpp"

#include <glm/glm.hpp>
#include <imgui.h>

#include <optional>
#include <string>

// What the tube of an old computer shows, see terminal.hpp. It is a Dear ImGui of its own that draws into a
// picture instead of the window.
class TubeScreen
{
public:
    TubeScreen();
    ~TubeScreen();
    TubeScreen(const TubeScreen&) = delete;
    TubeScreen& operator=(const TubeScreen&) = delete;

    GLuint picture() const;
    ImGuiContext* context() const;
    void onMouseButton(bool down);

    // Everything on the screen is drawn between these two, once per frame and with a UseContext around it.
    // "pointer" is where we look, from (0, 0) at the upper left to (1, 1), if we are near. Returns
    // whether that is on the screen. "paper" is for dark letters on a light screen, instead of the other way around.
    bool begin(const std::optional<glm::vec2>& pointer, double seconds, bool paper = false);
    void end();

private:
    ImGuiContext* ownContext;
    GLuint texture = 0;
    GLuint framebuffer = 0;
    bool inside = false;
    glm::vec2 place{0.0f};
};

// The letters and buttons on it.
namespace tube
{

constexpr float height = 267.0f;
constexpr float width = 340.0f;  // height times terminalScreenShape
constexpr float margin = 15.0f;
constexpr float letter = 7.0f;   // the font's width
constexpr float row = 15.0f;
constexpr float dim = 0.42f;
constexpr float normal = 0.80f;

// Only green reaches the screen, and how bright it is. On paper, how dark.
ImU32 bright(float part);

// Text that takes no input, at a place within the line.
void write(float x, float y, float light, const char* text);

// What goes on, on the last lines.
void writeStatus(std::string text, const char* help);

void line();
void label(const char* text);

// A word to click. It is dark on light if it is chosen, or if we look at it.
bool word(const char* text, bool chosen = false, bool last = false);

// A bar of blocks to drag. "even" makes equal steps multiply the value.
bool slider(const char* name, float& value, float low, float high, float step, const char* format, bool even = false);

std::string upper(std::string text);

} // namespace tube
