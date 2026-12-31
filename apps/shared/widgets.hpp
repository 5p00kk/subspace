#pragma once

#include "shared/program.hpp"

#include <imgui.h>

#include <span>
#include <string>

// The quiet building blocks of the menu, drawn on top of Dear ImGui.
namespace widgets
{

// Colours, spacing and font for the whole menu. Call once, after creating the context.
void setStyle();

// Call before and after the menu's contents. It fades in slowly when it was hidden.
bool beginMenu(const char* name, float width);
void endMenu();

// A key, or keys, and what they do.
struct Key
{
    const char* what;
    const char* key;
};

// A small heading, with its key on the right. The key may be null, here and below.
void heading(const char* text, const char* key = nullptr);

// Dim text that wraps, or bright if it matters.
void note(const char* text, bool important = false);

// A row of words to choose from. True if another one was chosen.
bool choice(const char* id, std::span<const char* const> names, int& chosen);

// The same for an enum whose values follow the names.
template <typename Enum>
bool choice(const char* id, std::span<const char* const> names, Enum& chosen)
{
    int number = static_cast<int>(chosen);
    const bool changed = choice(id, names, number);
    chosen = static_cast<Enum>(number);
    return changed;
}

// The same without a lasting choice: returns the one just clicked, or -1.
int presets(const char* id, std::span<const char* const> names);

// A row that switches something on and off, and one that does something once.
void toggle(const char* label, const char* key, bool& on);
bool action(const char* label, const char* key, bool highlighted = false);

// A row that shows or hides what follows. Returns whether it is open.
bool more(const char* label);

// A thin line with a knob. True while it is being changed. "even" makes equal steps
// multiply the value instead of adding to it.
bool slider(const char* label, float& value, float low, float high, bool even = false);

// The same for whole numbers.
bool slider(const char* label, int& value, int low, int high);

// A line of text to edit. True when Enter is pressed.
bool field(const char* label, std::string& text);

// One rule: a symbol, and the text that takes its place. "removed" is set when its cross is
// clicked.
bool rule(const char* id, std::string& symbol, std::string& text, bool& removed);

// Some room between two groups.
void gap(float height = 13.0f);

// The parts that every program's menu has. "drawingTime" is in milliseconds.
void title(const char* name, double drawingTime);
void volume(CommonSettings& settings);  // only while there is music
void keys(std::span<const Key> list);

// Between these, rows sit side by side in two columns, each starting with nextCell().
bool beginColumns(const char* id);
void nextCell();
void endColumns();

} // namespace widgets
