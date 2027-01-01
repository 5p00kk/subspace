#pragma once

#include "design.hpp"
#include "engine/core/gl.hpp"
#include "engine/music/keyboard.hpp"
#include "photos.hpp"
#include "settings.hpp"

#include <glm/glm.hpp>

#include <optional>
#include <string>

struct ImGuiContext;

// What the terminal beside the plant shows: the main rule of the next plant and what matters
// most besides, to be read and changed. The menu has the rest. Another page has the photos. It is a Dear ImGui of its own that draws into a picture instead of the window.
class Screen
{
public:
    // Keeps a reference to "photos".
    explicit Screen(Photos& photos);
    ~Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    // Draws the picture, once per frame. "pointer" is where we look, from (0, 0) at the upper
    // left to (1, 1), if we are near. "message" says why the last plant could not
    // grow, if it "failed".
    void draw(Design& design, Settings& settings, const std::optional<glm::vec2>& pointer, double seconds,
              const std::string& message, bool failed);

    GLuint picture() const;

    // The mouse button, and the keyboard. Keys that go up always have to be passed on, and all
    // of them while isTyping().
    void onMouseButton(bool down);
    void onKey(int key, bool down, int mods);
    void onText(unsigned int character);
    bool isTyping() const;

    // While the computer starts again in another place: which one, and for how many seconds already.
    struct Boot
    {
        const char* place;
        double seconds;
    };
    std::optional<Boot> boot;

    // Nothing but a bar on a black screen: how far it is, from 0 to 1.
    std::optional<double> loading;

    // Dark letters on a light screen, instead of the other way around.
    bool paper = false;

    // Whether the next plant is made up when it grows, instead of following the rules.
    bool surprise = false;

    // Whether something changed that has not grown yet.
    bool changed = false;

    // The plant on a photo that is to grow once more. Whoever does that empties this.
    std::optional<PlantRecord> again;

    // A key of the computer that is to be heard. Whoever plays it empties this.
    std::optional<engine::Key> pressed;

private:
    void drawPhotos();
    void drawBoot() const;
    void drawLoading() const;
    void drawContents(Design& design, Settings& settings, const std::string& message, bool failed);

    Photos& photos;
    bool onPhotos = false;   // that page is open
    std::size_t photo = 0;   // the one we see there
    double sureUntil = 0.0;  // until then, another click deletes it
    ImGuiContext* context;
    GLuint texture = 0;
    GLuint framebuffer = 0;
    bool typing = false;
    double nextPatter = 0.0;  // when a slider may be heard again
};
