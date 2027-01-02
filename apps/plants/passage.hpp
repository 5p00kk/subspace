#pragma once

#include "engine/core/camera.hpp"
#include "engine/music/music.hpp"
#include "engine/objects/terminal.hpp"
#include "engine/rendering/render_settings.hpp"
#include "screen.hpp"

#include <optional>

// The way to another place, through the computer. After a key was pressed we lean in to its screen, and
// it gets dark around it. The picture and the music are disturbed twice, and then they are gone. Only
// a bar on the black screen is still to be seen while the place changes behind it. Then the computer starts
// again and says where we are, and when it lets go of us we are there.
class Passage
{
public:
    // "place" is one of placeLooks.
    void start(int place, const engine::Camera& camera, const engine::RenderSettings& picture, engine::Music& music, float volume);

    // Returns which place to change to, once it is time for that.
    std::optional<int> update(double seconds, engine::Music& music);

    // Call once per frame, after the picture has got its look and the camera its space. Moves the
    // camera, and changes what the computer shows.
    void show(engine::Camera& camera, double aspect, engine::RenderSettings& picture, engine::TerminalState& terminals,
              Screen& screen, engine::Music& music, float volume);

    bool isUnderWay() const;

private:
    void moveCamera(engine::Camera& camera, const engine::RenderSettings& picture, double aspect) const;

    // Seconds. First since the key, and then since the computer starts again.
    static constexpr double timeToZoom = 0.5;
    static constexpr double screenShare = 0.72;  // of the height of our view
    static constexpr double timeToCut = engine::Music::timeToCut + engine::Music::delay;
    static constexpr double timeToCollapse = 0.22;
    static constexpr double timeToChange = timeToCut + 0.26;
    static constexpr double timeToLoad = 0.35;  // once the place is there, only so that the bar is seen
    static constexpr double timeToRead = 0.85;
    static constexpr double timeToLeave = 0.60;

    bool isOn = false;
    bool changed = false;
    bool there = false;    // the new place is behind the black screen
    bool arrived = false;  // the computer starts again
    int goal = 0;
    double step = 0.0;
    double time = 0.0;
    double loaded = 0.0;   // since the new place is there
    double sinceStart = 0.0;
    engine::Look before = engine::Look::Lab;
    engine::Camera outside{engine::Geometry::Flat, glm::dvec3(0.0), 0.0};  // where we stand meanwhile
};
