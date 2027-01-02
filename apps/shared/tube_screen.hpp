#pragma once

#include "engine/core/gl.hpp"

#include <glm/glm.hpp>
#include <imgui.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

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

    // While the keyboard belongs to it, something on the screen is chosen. The arrows choose something else, or move a bar, and
    // Enter is like a click. onKey() is for these, returns whether it was one of them, and makes bigger steps if "large".
    void useKeyboard(bool wanted);
    bool onKey(int key, bool large);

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

public:
    // What the widgets below need to know about the keyboard.
    struct Keyboard
    {
        struct Item
        {
            ImGuiID id;
            ImVec2 low;
            ImVec2 high;
            bool bar;
        };
        struct Press
        {
            int key;
            bool large;
        };
        bool on = false;
        std::vector<Press> waiting;
        std::vector<Item> before;  // everything that was on the screen in the last frame
        std::vector<Item> items;   // and in this one
        ImGuiID chosen = 0;
        bool enter = false;  // it is clicked now
        int steps = 0;       // or moved that far
        ImGuiID moved = 0;   // the last bar that was
        double movedAt = 0.0;
    };

private:
    void readKeys();

    Keyboard keyboard;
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

// Every screen looks the same: the computer's name and its pages on top, sections with a heading below, and what goes on in the last
// line, with a key that helps at its end. tabs() returns the page that is open from now on.
int tabs(const char* computer, std::span<const char* const> names, int open);
void heading(const char* text);
void writeStatus(std::string text, const char* key);
constexpr float contentTop = 37.0f;
constexpr float contentEnd = height - 32.0f;

void line();
void label(const char* text);

// A word to click. It is dark on light if it is chosen, or if we look at it.
bool word(const char* text, bool chosen = false, bool last = false);

// Puts the next word at the left edge, so that its letters are below those of the heading.
void startRow();

// One of some words, or off and on. True if that changed.
bool choice(const char* name, std::span<const char* const> words, int& chosen);
bool toggle(const char* name, bool& on);

// Something to leaf through. Returns -1 or 1 for the one before or after it, or more if a key was held down.
int stepper(const char* name, const char* text);

// For widgets of your own: whether the keyboard is at the last item, and whether Enter was pressed there.
struct Focus
{
    bool here = false;
    bool clicked = false;
};
Focus focusOn(ImGuiID id, const ImVec2& low, const ImVec2& high, bool bar = false);

// A bar of blocks to drag. "even" makes equal steps multiply the value.
bool slider(const char* name, float& value, float low, float high, float step, const char* format, bool even = false);

// Whether the last bar was released, or not moved by keys for a moment.
bool isReleased();

std::string upper(std::string text);

} // namespace tube
