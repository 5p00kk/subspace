#pragma once

#include "design.hpp"
#include "engine/core/gl.hpp"
#include "settings.hpp"

#include <glm/glm.hpp>

#include <optional>
#include <string>

struct ImGuiContext;

// What the terminal beside the plant shows: the main rule of the next plant and what matters
// most besides, to be read and changed. The menu has the rest. It is a Dear ImGui of its own that draws into a picture instead of the window.
class Screen
{
public:
    Screen();
    ~Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    // Draws the picture, once per frame. "pointer" is where we look, from (0, 0) at the upper
    // left to (1, 1), if we are near. "message" says why the last plant could not
    // grow, if it "failed". "onButton" is whether we look at the violet button.
    void draw(Design& design, Settings& settings, const std::optional<glm::vec2>& pointer, double seconds,
              const std::string& message, bool failed, bool onButton);

    GLuint picture() const;

    // The mouse button, and the keyboard. Keys that go up always have to be passed on, and all
    // of them while isTyping().
    void onMouseButton(bool down);
    void onKey(int key, bool down, int mods);
    void onText(unsigned int character);
    bool isTyping() const;

    // Whether the next plant is made up when it grows, instead of following the rules.
    bool surprise = false;

    // Whether something changed that has not grown yet.
    bool changed = false;

private:
    void drawContents(Design& design, Settings& settings, const std::string& message, bool failed, bool onButton);

    ImGuiContext* context;
    GLuint texture = 0;
    GLuint framebuffer = 0;
    bool typing = false;
};
