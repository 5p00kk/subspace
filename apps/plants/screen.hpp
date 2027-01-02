#pragma once

#include "design.hpp"
#include "engine/core/gl.hpp"
#include "engine/music/keyboard.hpp"
#include "photos.hpp"
#include "settings.hpp"
#include "shared/tube_screen.hpp"

#include <glm/glm.hpp>

#include <optional>
#include <string>

// What the terminal beside the plant shows: the next plant, its rules, and the photos of earlier ones. All of that is only set here, and
// grows once we snap our fingers. It is a Dear ImGui of its own that draws into a picture instead of the window.
class Screen
{
public:
    // Keeps a reference to "photos".
    explicit Screen(Photos& photos);
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    // Draws the picture, once per frame. "pointer" is where we look, from (0, 0) at the upper
    // left to (1, 1), if we are near. "message" says why the last plant could not
    // grow, if it "failed". While it is "locked" the keyboard is for this screen.
    void draw(Design& design, Settings& settings, const std::optional<glm::vec2>& pointer, double seconds,
              const std::string& message, bool failed, bool locked = false);

    GLuint picture() const;

    // The mouse button, and the keyboard. Keys that go up always have to be passed on, and all
    // of them while isTyping().
    void onMouseButton(bool down);
    void onKey(int key, bool down, int mods);
    void onText(unsigned int character);
    bool isTyping() const;

    // The keyboard while it is locked and nobody types: the arrows, Enter and Tab.
    void onLockedKey(int key, int mods);
    void stopTyping();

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

    // The plant on a photo that was chosen to grow once more, exactly as it was unless something has changed since.
    std::optional<PlantRecord> again;

    // Call once the next plant grows.
    void settle();

    // A key of the computer that is to be heard. Whoever plays it empties this.
    std::optional<engine::Key> pressed;

private:
    enum class Page
    {
        Plant,
        Rules,
        Photos
    };
    void drawPlant(Design& design, Settings& settings);
    void drawRules(Design& design);
    void drawPhotos(Design& design, Settings& settings);
    void drawBoot() const;
    void drawLoading() const;
    void drawContents(Design& design, Settings& settings, const std::string& message, bool failed, bool locked);
    void openPage(Page other);

    Photos& photos;
    Page page = Page::Plant;
    std::size_t photo = 0;   // the one we see there, among those of plants
    double sureUntil = 0.0;  // until then, another click deletes it
    TubeScreen tube;
    bool typing = false;
    double nextPatter = 0.0;  // when a slider may be heard again
};
