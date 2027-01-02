#pragma once

#include "engine/core/gl.hpp"
#include "engine/objects/physarum.hpp"
#include "engine/rendering/mold_film.hpp"
#include "engine/rendering/physarum_lab.hpp"
#include "photos.hpp"
#include "shared/tube_screen.hpp"

#include <glm/glm.hpp>

#include <cstddef>
#include <optional>
#include <string>

// What the computer beside the slime mold shows: the mold itself, and how to control it.
class PhysarumComputer
{
public:
    // Keeps a reference to "mold".
    explicit PhysarumComputer(engine::Physarum& mold);

    // Once per frame. Lets the mold grow. "pointer" is where we look, from (0, 0) at the upper left to (1, 1), if we
    // are near. While it is "locked" the keyboard is for this screen: see onKey().
    void update(const std::optional<glm::vec2>& pointer, double seconds, bool locked = false);
    void onKey(int key, int mods);  // the arrows, Enter and Tab

    GLuint picture() const;
    void onMouseButton(bool down);

    // Lets it grow from nothing at once. What was chosen on the computer waits for startOrPause() instead.
    void restart();
    void startOrPause();
    void switchOff();  // the mold is gone then, but not what was chosen
    void startOrStopFilm();  // a video of the mold, in the folder of the photos
    void stopFilm();

    struct Film
    {
        std::string path;
        PhotoNotes notes;
    };
    std::optional<Film> takeFilm();  // once after it is saved

    engine::Picture photo();  // of the mold alone
    PhotoNotes notes() const;
    bool waits() const;  // for us to let it grow
    engine::MoldColor color() const;  // without any mold while it waits

private:
    enum class Page
    {
        Presets,
        Agents,  // what they do
        Trails,  // what becomes of what they leave behind
        System   // how large and how fast, and the film
    };
    void draw(const std::optional<glm::vec2>& pointer, double seconds, bool locked);
    void openPage(Page other);
    void takeSize();
    void drawPresets();
    void drawAgents();
    void drawTrails();
    void drawSystem();
    void changeRules();
    void drawMold(const ImVec2& corner, float high) const;
    void choose(std::size_t number);
    void waitForStart();

    engine::Physarum& mold;
    engine::MoldFilm film{PROJECT_FOLDER "/recordings"};
    PhotoNotes filmNotes;  // of the last one
    engine::PhysarumRules rules;
    glm::ivec2 size{0};  // in cells, once it grows
    std::optional<std::size_t> preset;  // unless a rule was changed since
    std::size_t colorNumber = 0;
    Page page = Page::Presets;
    float millions = 0.0f;  // of cells
    float speed = 120.0f;   // steps per second
    bool paused = true;
    bool fast = false;  // it grows as fast as it can, and the room moves less smoothly
    TubeScreen tube;
};
