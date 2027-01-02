#include "shared/comfort.hpp"

#include "engine/core/uniforms.hpp"
#include "shared/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace engine;

static const Comfort comfortPresets[] = {
    {},  // the usual way
    {.bobbing = 0.0f, .knees = 0.0f, .walkingSpeed = 2.8f, .turning = 0.6f, .dot = 0.6f, .edges = 0.6f}};
static const char* const presetNames[] = {"Normal", "Comfort"};
static_assert(std::size(comfortPresets) == std::size(presetNames));

Gait Comfort::gait() const
{
    return {static_cast<double>(walkingSpeed), static_cast<double>(bobbing), static_cast<double>(knees)};
}

void drawComfort(Comfort& comfort, bool canJump)
{
    widgets::heading("Preset");
    const auto same = std::find(std::begin(comfortPresets), std::end(comfortPresets), comfort);
    int chosen = same == std::end(comfortPresets) ? -1 : static_cast<int>(same - std::begin(comfortPresets));
    if (widgets::choice("preset", presetNames, chosen))
    {
        comfort = comfortPresets[chosen];
    }
    widgets::gap();

    widgets::heading("Movement");
    widgets::slider("Walking", comfort.walkingSpeed, 1.4f, 6.0f);
    widgets::slider("Mouse", comfort.turning, 0.2f, 2.0f);
    widgets::slider("Head bob", comfort.bobbing, 0.0f, 1.0f);
    if (canJump)
    {
        widgets::slider("Knees", comfort.knees, 0.0f, 1.0f);
    }
    widgets::gap();

    widgets::heading("Picture");
    widgets::slider("Middle dot", comfort.dot, 0.0f, 1.0f);
    widgets::slider("Dark edges", comfort.edges, 0.0f, 1.0f);
    widgets::note("The dot gives the eyes something that stays still. The edges only get dark while the view moves.");
    widgets::gap();
}

ComfortView::ComfortView()
    : programs({"fullscreen.vert"}, {"comfort.frag"})
{
}

void ComfortView::changeRoom()
{
    roomChanged = true;
}

void ComfortView::draw(const Comfort& comfort, const Camera& camera, bool showDot, double seconds, int width, int height)
{
    // What the picture really does counts, whether we walk, fly, turn or are moved.
    const glm::dmat3 turning = camera.turning();
    const glm::dvec3 place = camera.floorOffset() + glm::dvec3(0.0, camera.eyeHeight(), 0.0);
    if (roomChanged)
    {
        lastTurning = turning;
        lastPlace = place;
        roomChanged = false;
    }
    const glm::dmat3 change = glm::transpose(lastTurning) * turning;
    const double angle = std::acos(std::clamp(0.5 * (change[0][0] + change[1][1] + change[2][2] - 1.0), -1.0, 1.0));
    const double time = std::max(seconds, 1e-4);
    const double walking = glm::smoothstep(0.3, 2.5, glm::length(place - lastPlace) / time);  // units per second
    const double looking = glm::smoothstep(0.15, 1.5, angle / time);                           // radians per second
    lastTurning = turning;
    lastPlace = place;

    // Dark at once, but in no hurry to go away, so that it does not flicker.
    const float goal = static_cast<float>(std::max(walking, looking));
    const float part = static_cast<float>(seconds);
    moving += (goal - moving) * (1.0f - std::exp(-(goal > moving ? 8.0f : 2.5f) * part));
    dot += ((showDot ? comfort.dot : 0.0f) - dot) * (1.0f - std::exp(-12.0f * part));
    const float edges = comfort.edges * moving;
    if (dot < 0.004f && edges < 0.004f)
    {
        return;
    }

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    const GLuint program = programs.use(Look::Simple);  // the same for all of them
    setUniform(program, "pictureSize", glm::vec2(width, height));
    setUniform(program, "dotBrightness", dot);
    setUniform(program, "edges", edges);
    screen.draw();
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
