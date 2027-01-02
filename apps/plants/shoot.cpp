#include "shoot.hpp"

#include "engine/core/draw_target.hpp"
#include "engine/music/camera_sound.hpp"
#include "engine/objects/hands.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace engine;

void Shoot::start(Renderer& renderer)
{
    renderer.raiseCamera(true);
    stage = Stage::Raising;
}

bool Shoot::update(double seconds, Renderer& renderer, Music& music, float volume)
{
    const double before = 0.15;  // seconds until it is wound up
    const double opens = Music::delay + mirrorGoesUp - Hands::shutterTime;  // after the sound began
    const double shuts = Music::delay + mirrorFalls - Hands::shutterTime;
    const double after = 0.35;
    time += seconds;
    if (stage == Stage::Raising && renderer.cameraIsUp())
    {
        stage = Stage::Aiming;
        time = 0.0;
    }
    else if (stage == Stage::Aiming && time > before)
    {
        music.playShutter(volume);
        stage = Stage::Winding;
        time = 0.0;
    }
    else if (stage == Stage::Winding && time > opens)
    {
        renderer.openShutter(true);
        stage = Stage::Looking;
    }
    else if (stage == Stage::Looking && time > shuts)
    {
        renderer.openShutter(false);
        stage = Stage::Shut;
    }
    else if (stage == Stage::Shut && time > shuts + after)
    {
        renderer.raiseCamera(false);
        stage = Stage::Lowering;
    }
    else if (stage == Stage::Lowering && renderer.cameraIsAway())
    {
        stage = Stage::Idle;
    }
    return stage != Stage::Idle;
}

Picture takePhoto(const std::function<void(int width, int height)>& draw, int width, int height)
{
    const int leastHeight = 1440;
    const int photoHeight = std::max(height, leastHeight);
    const int photoWidth = static_cast<int>(std::lround(static_cast<double>(photoHeight) * width / height));
    try
    {
        LargePicture large(photoWidth, photoHeight);
        draw(large.drawWidth(), large.drawHeight());
        return large.read();
    }
    catch (const std::runtime_error& error)
    {
        std::fprintf(stderr, "a photo as large as the window: %s\n", error.what());
    }
    draw(width, height);
    return readScreen(width, height);
}
