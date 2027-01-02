// A corridor with two labs. In one of them grows a plant from rules, and in the other one a slime mold.
//
//     ./run-nvidia.sh plants [lab1 | lab2 | cinema | glitch]
//
// We start in the corridor, or right away in one of these places. Esc asks whether to exit.
//
// The doors open by themselves, but that of the lab stays shut while space is curved. The terminal beside the plant shows its rules. Look at its screen to change them with the
// mouse and the keyboard, and click anywhere else to grow the result, or with the right button
// for another one like it. Both buttons together change between flat and hyperbolic space. W, A,
// S and D walk, and C makes the terminal vanish. F12 opens a menu with everything there is, for
// debugging, and Tab leads to its next page. Pressing the mouse wheel or Print Screen takes a photo, which the terminal can show later on.
//
// F takes us to the screen that we look at, and Esc back again: those of both computers, that of the cinema and the big one
// with the mold. At a computer the keyboard is for its screen then. Tab turns the page, the arrows choose something or move a bar,
// with Shift in bigger steps, and Enter is like a click. That only sets things: snap the fingers to grow them, once you are back.
//
// The small coloured keys on the terminal lead to other places. The white one leads to the lab, and from there into the glitch. Pull the cable at the back of it in the lab, and
// everything slows down and the lamps go out. A cord in the dark turns the light on again.
//
// On the wall of the corridor, where a third lab would be, is a light switch. It turns everything off, and then there is a
// curtain at the far end. It leads to a cinema that shows all photos and videos of the mold. Click the seat under the
// lamp to sit down. F rests our view on the screen, and Esc frees it again. In between D deletes what we see, after a question.
// The left and right buttons, the arrows and the wheel change the photo. Walking, while the view is free,
// stands up again. The gap in the curtain behind you leads back.
//
// The slime mold grows on a big screen. Choose one on the computer there. The left
// button lets it grow, or pause, and the right one starts it again. Press F while you look at the
// big screen, and it fills the view. A photo of it then shows nothing but the mold. F9, or RECORD on the computer, films the mold.
// The small radio plays the music of the other places: click it for the next one, or with the right button for the one
// before, and F switches it on or off.

#include "engine/core/draw_target.hpp"
#include "engine/engine.hpp"
#include "engine/objects/arm.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/moon.hpp"
#include "engine/objects/mountain.hpp"
#include "engine/objects/terminal.hpp"
#include "caption.hpp"
#include "cinema_visit.hpp"
#include "corridor_visit.hpp"
#include "crossing.hpp"
#include "design.hpp"
#include "doorway.hpp"
#include "gardener.hpp"
#include "panel.hpp"
#include "passage.hpp"
#include "physarum_visit.hpp"
#include "plants.hpp"
#include "screen.hpp"
#include "screen_lock.hpp"
#include "steps.hpp"
#include "settings.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>

using namespace engine;

// What a snap of the fingers does to the plant.
enum class Magic
{
    None,
    Grow,        // what the terminal says, exactly
    Vary,        // the same rules, but with some chance
    ChangeSpace  // flat or hyperbolic
};

// Where the program starts.
enum class Start
{
    Corridor,
    PlantsLab,
    MoldLab,
    Cinema,
    Glitch
};

// What the callbacks can reach.
struct App
{
    Settings settings;
    Controls controls;
    Photos photos{PROJECT_FOLDER "/recordings"};
    Screen screen{photos};
    ScreenLock screenLock;       // to the terminal's screen
    bool aiming = false;         // we look at the terminal's screen
    bool nearKeys = false;       // or anywhere at the terminal
    std::optional<int> onKey;    // or at one of its coloured keys, see placeLooks
    bool onSwitch = false;       // or at the cable behind the terminal in the lab, the cord in the dark, or the switch in the corridor
    CinemaVisit cinema{photos};
    int wheel = 0;               // how far it was turned since the last frame, only for the cinema
    std::unique_ptr<PhysarumVisit> physarum;
    Room room = Room::Corridor;  // where we are now; the settings say where we want to be
    int tune = 0;                // the radio in the lab of the mold, see Radio::tune()
    bool flip = false;           // which was used since the last frame
    std::optional<int> travel;   // to one of placeLooks
    bool travelling = false;     // and nothing else can be done meanwhile
    bool failing = false;        // the same while the lamps of the lab go out
    bool leftSnap = false;       // a mouse button went down for the plant since the last frame
    bool rightSnap = false;
    bool askToDelete = false;    // see CinemaVisit::Input
    bool yes = false;
    bool no = false;
    bool lock = false;           // the same for F, which takes us to a screen
    bool unlock = false;         // and for Esc, which leads back
    bool nextTab = false;        // of the menu
    bool shoot = false;          // so did the wheel, or Print Screen, for a photo
    bool shooting = false;       // the camera is out, and nothing else can be done
    bool askToExit = false;      // the question is on the screen
};

// Whether our view rests on a screen, wherever we are.
static bool isLocked(const App& app)
{
    return app.cinema.isLocked() || app.screenLock.isInside() || (app.room == Room::Physarum && app.physarum->isLocked());
}

// Keys for the computer that we are locked to, while nobody types. Returns whether there is one.
static bool useComputer(App& app, int key, int action, int mods)
{
    const bool plants = app.room == Room::Plants && app.screenLock.isInside();
    const bool mold = app.room == Room::Physarum && app.physarum->usesKeyboard();
    if ((!plants && !mold) || action == GLFW_RELEASE)
    {
        return plants || mold;
    }
    if (plants)
    {
        app.screenLock.hidePointer();
        app.screen.onLockedKey(key, mods);
    }
    else
    {
        app.physarum->onKey(key, mods);
    }
    return true;
}

static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int mods)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_F11)
    {
        if (action == GLFW_PRESS)
        {
            app.controls.onKey(window, key, app.settings);  // at any time, even while typing
        }
        return;
    }
    if (app.askToExit && action != GLFW_RELEASE)
    {
        // Nothing but the answer, and a key that is still held down is none.
        const bool enter = key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER;
        if (action == GLFW_PRESS && (enter || key == GLFW_KEY_ESCAPE))
        {
            app.askToExit = false;
            glfwSetWindowShouldClose(window, enter ? GLFW_TRUE : GLFW_FALSE);
        }
        return;
    }
    if (key == GLFW_KEY_TAB && app.controls.showMenu)
    {
        app.nextTab = app.nextTab || action == GLFW_PRESS;
        return;
    }
    if (action == GLFW_PRESS && !app.shooting && !Menu::wantsKeyboard())
    {
        if (key == GLFW_KEY_F && !isLocked(app) && !app.screen.isTyping())
        {
            app.lock = true;
            return;
        }
        if (key == GLFW_KEY_ESCAPE && !app.cinema.isAsking() && isLocked(app))
        {
            app.unlock = true;
            return;
        }
    }
    if (app.cinema.isAway() && action == GLFW_PRESS && !Menu::wantsKeyboard())
    {
        const bool enter = key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER;
        if (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT)
        {
            app.wheel += key == GLFW_KEY_LEFT ? 1 : -1;
        }
        app.askToDelete = app.askToDelete || (key == GLFW_KEY_D && app.cinema.isLocked());
        if (app.cinema.isAsking() && (enter || key == GLFW_KEY_ESCAPE))
        {
            (enter ? app.yes : app.no) = true;
            return;
        }
    }
    const bool busy = app.shooting || app.travelling || app.failing || (app.cinema.isUnderWay() && key != GLFW_KEY_F12);
    if (busy && action != GLFW_RELEASE && key != GLFW_KEY_ESCAPE)
    {
        return;
    }
    if (app.room == Room::Physarum && key == GLFW_KEY_F9 && action == GLFW_PRESS)
    {
        app.physarum->startOrStopFilm();
        return;
    }
    if (key == GLFW_KEY_F12)
    {
        if (action == GLFW_PRESS)
        {
            app.controls.showOrHideMenu();
        }
        return;
    }
    if (key == GLFW_KEY_PRINT_SCREEN && action == GLFW_PRESS)
    {
        app.shoot = app.controls.steering;
        return;
    }
    if (!app.screen.isTyping() && !Menu::wantsKeyboard() && action != GLFW_RELEASE && useComputer(app, key, action, mods))
    {
        return;
    }
    if (app.room != Room::Plants && key != GLFW_KEY_ESCAPE)
    {
        return;
    }
    const bool typing = app.screen.isTyping();
    if (typing || action == GLFW_RELEASE)
    {
        app.screen.onKey(key, action != GLFW_RELEASE, mods);
        if (typing && action == GLFW_PRESS)
        {
            const bool wide = key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE || key == GLFW_KEY_BACKSPACE;
            app.screen.pressed = wide ? Key::Wide : Key::Letter;
        }
    }
    if (typing || action != GLFW_PRESS || Menu::wantsKeyboard())
    {
        return;
    }
    switch (key)
    {
    case GLFW_KEY_C:
        app.settings.showTerminal = !app.settings.showTerminal;
        break;
    case GLFW_KEY_ESCAPE:
        app.askToExit = true;
        break;
    default:
        break;  // the mouse does everything else
    }
}

static void onText(GLFWwindow* window, unsigned int character)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app.screen.isTyping() && !app.shooting && !app.cinema.isUnderWay())
    {
        app.screen.onText(character);
    }
}

static void onMouseButton(GLFWwindow* window, int button, int action, int /*mods*/)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    const bool down = action == GLFW_PRESS;
    const bool left = button == GLFW_MOUSE_BUTTON_LEFT;
    if (left && !down)
    {
        app.screen.onMouseButton(false);
        if (app.physarum)
        {
            app.physarum->onMouseButton(false);
        }
    }
    if (down)
    {
        app.askToExit = false;  // we go on instead
    }
    if (down && app.shooting)
    {
        return;
    }
    if (down && app.controls.steering)
    {
        if (app.cinema.isAway())
        {
            app.leftSnap = app.leftSnap || left;
            app.rightSnap = app.rightSnap || button == GLFW_MOUSE_BUTTON_RIGHT;
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
        {
            app.shoot = true;
        }
        else if (app.room == Room::Corridor && app.onSwitch)
        {
            app.flip = app.flip || left;
        }
        else if (app.room != Room::Plants)
        {
            if (left && app.room == Room::Physarum && app.physarum->aims())
            {
                app.physarum->onMouseButton(true);
            }
            else if (app.room == Room::Physarum && app.physarum->aimsAtRadio())
            {
                app.tune = left ? 1 : button == GLFW_MOUSE_BUTTON_RIGHT ? -1 : app.tune;
            }
            else if (app.room != Room::Physarum || !app.physarum->usesKeyboard())
            {
                app.leftSnap = app.leftSnap || left;
                app.rightSnap = app.rightSnap || button == GLFW_MOUSE_BUTTON_RIGHT;
            }
        }
        else if (left && app.aiming)
        {
            app.screen.onMouseButton(true);
        }
        else if (left && app.onKey)
        {
            app.travel = app.onKey == labPlace && app.settings.place == labPlace ? glitchPlace : app.onKey;
        }
        else if (left && app.onSwitch)
        {
            app.flip = true;
        }
        else if (!app.nearKeys && !app.onSwitch && !app.onKey && (left || button == GLFW_MOUSE_BUTTON_RIGHT))
        {
            // Not at anything, so it is for the plant.
            (left ? app.leftSnap : app.rightSnap) = true;
        }
    }
    app.controls.onMouseButton(action);
}

static void onScroll(GLFWwindow* window, double /*across*/, double up)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app.controls.steering && app.cinema.isUnderWay() && up != 0.0)
    {
        app.wheel += up > 0.0 ? -1 : 1;
    }
}

// Snaps the fingers of the hand on the side of the mouse button, and says when that is heard and
// when it takes effect. Both buttons at almost the same time snap both hands, which is another
// thing to do.
class Gesture
{
public:
    // Returns what to do, once that is certain.
    Magic update(double seconds, bool leftDown, bool rightDown, Renderer& renderer, Music& music, float volume)
    {
        left -= seconds;
        undecided -= seconds;
        if (left <= 0.0 && (leftDown || rightDown))
        {
            left = static_cast<double>(Hands::timeToClick);
            undecided = timeForBoth;
            leftHand = rightHand = false;
        }
        if (undecided > 0.0)
        {
            if (leftDown && !leftHand)
            {
                leftHand = true;
                renderer.snapFingers(true);
            }
            if (rightDown && !rightHand)
            {
                rightHand = true;
                renderer.snapFingers(false);
            }
            if (leftHand && rightHand)
            {
                undecided = 0.0;
            }
        }
        if (undecided > 0.0 || (!leftHand && !rightHand))
        {
            return Magic::None;
        }

        // The sound comes a little later than the decision.
        if (!decided)
        {
            decided = true;
            return leftHand && rightHand ? Magic::ChangeSpace : leftHand ? Magic::Grow : Magic::Vary;
        }
        if (left < Music::delay)
        {
            if (leftHand && !silent)
            {
                music.playSnap(volume);
            }
            if (rightHand && !silent)
            {
                music.playDeepSnap(volume);
            }
            leftHand = rightHand = decided = silent = false;
        }
        return Magic::None;
    }

    bool isWaiting() const
    {
        return left > 0.0;
    }

    // Something else makes the sound of this one.
    void beSilent()
    {
        silent = true;
    }

    // Seconds until it is heard and takes effect.
    double timeLeft() const
    {
        return left;
    }

private:
    static constexpr double timeForBoth = 0.17;  // seconds in which the other button can follow

    double left = 0.0;  // seconds until it takes effect
    double undecided = 0.0;
    bool leftHand = false;  // these snap, and are not heard yet
    bool rightHand = false;
    bool decided = false;
    bool silent = false;
};

// From 0 for light to 1 for none, and below 0 for too much of it, some seconds after the plug gave way. The lamps already flicker while
// we tug at it, and flare up when it comes out. They are dim as it falls, and go out when it hits the floor. Then they try once more.
static float failingAt(double seconds)
{
    const double changes[][2] = {{-0.22, 0.0}, {-0.16, 0.65}, {-0.08, 0.0}, {-0.02, 0.85}, {0.05, -0.8}, {0.14, 1.0}, {0.78, 0.50}, {1.02, 1.0}, {1.10, 0.35}};  // until when, and how dark
    for (const auto& [until, dark] : changes)
    {
        if (seconds < until)
        {
            return static_cast<float>(dark > 0.0 && dark < 1.0 ? dark + 0.015 * std::sin(61.0 * seconds) : dark);
        }
    }
    return 1.0f;
}

// The light in the lab. The cable of the computer leads into the dark, where the plant is mold, and the cord there leads back. On the way into
// the dark everything gets slower, and we hear that too.
class Lights
{
public:
    void pull(bool dark, Renderer& renderer, Music& music, float volume)
    {
        if (left > 0.0 || isFailing())
        {
            return;
        }
        if (dark)
        {
            music.playSwitch(volume);
            left = Music::delay;
        }
        else
        {
            renderer.reachForPlug();
            failing = true;
            tugged = heard = false;
            sincePull = 0.0;
            plug = plugSpeed = glm::vec3(0.0f);
            jolt = glm::dvec2(0.0);
        }
    }

    bool isFailing() const
    {
        return failing;
    }

    // Until the plug lies on the floor we cannot move, and look at it.
    bool holdsUs() const
    {
        return failing && sinceOut() < 1.0;
    }

    void turnUs(Camera& camera, const Tree& terminal, double seconds)
    {
        if (!holdsUs())
        {
            return;
        }

        // Up close to grab it, and then it throws us back a little.
        const bool out = sinceOut() > 0.0;
        const float distance = out ? 1.45f : 0.90f;
        const glm::vec3 beside = out ? 0.45f * plug : glm::vec3(0.0f, -0.03f, 0.0f);
        const double part = 1.0 - std::exp(-(out ? 4.5 : 13.0 * glm::smoothstep(0.0, 0.3, sincePull)) * seconds);
        const glm::dvec3 from = camera.floorOffset();
        const glm::dvec3 to = glm::mix(from, beforeCable(camera, terminal, distance, beside).place, part);
        camera.setFloorPlace(to.x, to.z);
        const glm::dvec3 way = beforeCable(camera, terminal, distance, beside).way;
        camera.turn(std::atan2(-way.x, -way.z) * part, std::atan2(way.y, std::hypot(way.x, way.z)) * part);

        // The jerk goes through our head as well.
        const double since = std::max(sinceOut(), 0.0);
        const glm::dvec2 now = out ? std::exp(-6.5 * since) * glm::dvec2(0.030 * std::sin(33.0 * since), 0.075 * std::sin(21.0 * since)) : glm::dvec2(0.0);
        camera.turn(now.x - jolt.x, now.y - jolt.y);
        jolt = now;
    }

    // How fast time goes by in the lab. 1 is as it should be.
    double pace() const
    {
        return failing ? glm::mix(1.0, 0.12, glm::clamp(sinceOut() / Music::timeToStop, 0.0, 1.0)) : 1.0;
    }

    // Returns whether we are in the dark since just now.
    bool update(double seconds, Settings& settings, RenderSettings& picture, TerminalState& terminals, Music& music, float volume)
    {
        const bool dark = picture.look == Look::Dark;
        bool wentOff = false;
        picture.outage = 0.0f;
        picture.blackout = false;
        if (failing)
        {
            sincePull += seconds;
            if (!tugged && sincePull > static_cast<double>(plugTug) - Music::delay)
            {
                tugged = true;
                music.playSwitch(0.5f * volume);
            }
            if (!heard && sinceOut() > -Music::delay)
            {
                heard = true;
                music.playPowerCut(volume);
                music.playWindDown(volume);
            }
            movePlug(static_cast<float>(std::min(seconds, 0.05)));
            picture.outage = failingAt(sinceOut());
            terminals.unplugged = plug;
            terminals.sinceSparks = static_cast<float>(sinceOut());
            terminals.power = static_cast<float>(1.0 - glm::clamp(sinceOut() / 0.35, 0.0, 1.0));
            const bool elsewhere = picture.look != Look::Lab;  // the menu can lead there
            if (isOut || elsewhere)
            {
                if (!elsewhere)
                {
                    settings.growth = Growth::Mold;
                    settings.place = labPlace;
                    wentOff = true;
                }
                failing = isOut = false;
                quiet = 0.5;
                picture.outage = 0.0f;
                terminals.unplugged = glm::vec3(0.0f);
                terminals.sinceSparks = -1.0f;
                terminals.power = 1.0f;
            }
            else if (sinceOut() >= Music::timeToStop)
            {
                // Making the dark can take a moment, so the picture is black one frame earlier.
                isOut = picture.blackout = true;
                music.hush(true);
            }
        }
        else if (quiet > 0.0)
        {
            quiet -= std::min(seconds, 0.05);
            music.hush(quiet > 0.0);
        }
        if (left > 0.0)
        {
            left -= seconds;
            if (left <= 0.0 && dark)
            {
                settings.growth = Growth::Tree;
                settings.place = labPlace;
                starting = true;
                sinceStart = 0.0;
            }
        }

        // The cord goes down with our hand, and swings back.
        const double goal = dark && left > 0.0 ? 0.16 : 0.0;
        cord += (goal - cord) * (1.0 - std::exp(-(goal > 0.0 ? 22.0 : 7.0) * seconds));
        picture.cordPull = static_cast<float>(cord);

        // Old lamps flicker twice before they burn. They wait until the plant is there.
        if (starting && !dark)
        {
            sinceStart += std::min(seconds, 0.05);
            starting = sinceStart < 0.50;
            picture.blackout = starting && (sinceStart < 0.05 || (sinceStart > 0.11 && sinceStart < 0.27) || (sinceStart > 0.33 && sinceStart < 0.46));
        }
        return wentOff;
    }

private:
    // Seconds since the plug gave way.
    double sinceOut() const
    {
        return sincePull - static_cast<double>(plugOut);
    }

    // It comes along with our hand, and then it falls to the floor. In the computer's own frame, where -z is towards us.
    void movePlug(float seconds)
    {
        const float since = static_cast<float>(sinceOut());
        const float timeInHand = 0.15f;
        if (since < 0.0f)
        {
            const float part = static_cast<float>(sincePull - static_cast<double>(plugTug)) / 0.06f;
            plug = glm::vec3(0.0f, 0.0f, -0.022f * std::exp(-part * part));
        }
        else if (since < timeInHand)
        {
            const float part = std::sin(1.5708f * since / timeInHand);
            plug = part * glm::vec3(-0.12f, 0.03f, -0.38f);
            plugSpeed = glm::vec3(-0.75f, 1.1f, -0.15f);
        }
        else
        {
            plugSpeed.y -= 9.8f * seconds;
            plug += plugSpeed * seconds;
            const float floor = 0.045f - plugHeight;
            if (plug.y < floor)
            {
                plug.y = floor;
                plugSpeed *= glm::vec3(0.45f, -0.32f, 0.45f);
            }
        }
    }

    double left = 0.0;  // seconds until the click is heard that turns the light on
    double cord = 0.0;  // units that it is pulled down
    double sinceStart = 0.0;
    bool starting = false;
    bool failing = false;
    bool isOut = false;      // the last lamp is off, but we are still in the lab
    double sincePull = 0.0;  // seconds since our hand went for the plug
    bool tugged = false;     // whether we were heard to
    bool heard = false;      // the same for when it came out
    glm::vec3 plug{0.0f};    // see TerminalState::unplugged
    glm::vec3 plugSpeed{0.0f};
    glm::dvec2 jolt{0.0};    // how far our view is off, in radians: left and up
    double quiet = 0.0;      // seconds of silence that are left
};

// While a photo is taken: a hand covers the eyes, its fingers open and shut with the camera's mirror, and it
// goes away.
class Shoot
{
public:
    void start(Renderer& renderer)
    {
        renderer.raiseCamera(true);
        stage = Stage::Raising;
    }

    // Returns whether that is still going on.
    bool update(double seconds, Renderer& renderer, Music& music, float volume)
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

private:
    enum class Stage
    {
        Idle,
        Raising,
        Aiming,
        Winding,  // the camera, which can be heard
        Looking,
        Shut,
        Lowering
    };
    Stage stage = Stage::Idle;
    double time = 0.0;  // seconds since it began
};

// Makes the terminal vanish and come back, just when that is heard.
class Vanishing
{
public:
    void update(double seconds, bool wanted, Music& music, float volume, bool& shown)
    {
        if (wanted == shown)
        {
            left = 0.0;
            return;
        }
        if (left <= 0.0)
        {
            music.playBeep(wanted, volume);
            left = Music::delay;
        }
        left -= seconds;
        if (left <= 0.0)
        {
            shown = wanted;
        }
    }

private:
    double left = 0.0;  // seconds until it is heard
};

// Changes the design as asked. Returns whether there is something to grow.
static bool apply(Magic magic, Design& design, Screen& screen, Settings& settings)
{
    if (magic == Magic::None)
    {
        return false;
    }
    if (magic == Magic::Grow && screen.surprise)
    {
        design.makeRandom(settings);
    }
    else if (!design.enter(settings))
    {
        return false;  // the terminal says what is wrong
    }
    const bool canBend = settings.growth == Growth::Tree && existsIn(placeLooks[settings.place], Space::Hyperbolic);
    if (magic == Magic::Grow)
    {
        design.followRules();
    }
    else if (magic == Magic::Vary)
    {
        design.varyAgain();
    }
    else if (magic == Magic::ChangeSpace && canBend)
    {
        settings.space = settings.space == Space::Flat ? Space::Hyperbolic : Space::Flat;
    }
    return true;
}

static Ground groundOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Ground::Tiles;
    case Look::Glitch:
        return Ground::Grid;
    case Look::Jungle:
        return Ground::Moss;
    case Look::Moon:
        return Ground::Dust;
    case Look::Mountain:
        return Ground::Snow;
    case Look::Dark:
        return Ground::Soft;
    default:
        return Ground::Sand;
    }
}

static Mood moodOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Mood::Room;
    case Look::Jungle:
        return Mood::Rainy;
    case Look::Moon:
        return Mood::Deep;
    case Look::Glitch:
        return Mood::Broken;
    case Look::Mountain:
        return Mood::Temple;
    case Look::Dark:
        return Mood::Gloomy;
    default:
        return Mood::Calm;
    }
}

// The moon is a quiet place, so its music stays farther away than that of the others.
static float musicShareOf(Look look)
{
    return look == Look::Moon ? 0.6f : 1.0f;
}

// A photo is sharp on a large screen too, however small the window is.
static Picture takePhoto(const std::function<void(int width, int height)>& draw, int width, int height)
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

static void run(GLFWwindow* window, Start place)
{
    const LSystem start = roundPlant();
    App app;
    app.controls.showMenu = false;
    app.controls.steering = true;
    glfwSetWindowUserPointer(window, &app);
    glfwSetKeyCallback(window, onKey);
    glfwSetCharCallback(window, onText);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetScrollCallback(window, onScroll);

    RenderSettings picture;
    picture.look = placeLooks[app.settings.place];
    Renderer renderer(makePlantScene(start, picture.look));
    Design design(start);
    Gardener gardener(start);
    gardener.plant(design.plant());  // to find out how long F is
    Panel panel(window, design);
    Gesture gesture;
    Magic snap = Magic::None;  // for the slime mold, until it is heard
    CorridorVisit corridor;
    Doorway doorway;
    AutoDoor labDoor;
    Crossing crossing;
    Passage passage;
    Lights lights;
    Vanishing vanishing;
    Shoot shoot;
    TerminalState terminals;
    DrawTimer drawTimer;
    ComfortView comfortView;
    Music music;
    const glm::dvec3 entrance(0.0, 0.0, 7.0);
    Camera camera(Geometry::Flat, entrance, 0.0);
    Walker walker;
    Steps footsteps;
    walker.stand(camera, groundIn(picture.look));

    // Drawing the lab for the first time takes a while, so that is done before we start, and not behind its door.
    renderer.draw(camera, picture, 64, 64);

    // Its door and that of the mold can open at any time, and then we look right into them.
    app.physarum = std::make_unique<PhysarumVisit>();
    app.physarum->updateFromOutside(0.0);
    app.physarum->draw(renderer, 64, 64);
    bool plantsReady = true;

    if (place == Start::PlantsLab)
    {
        app.room = app.settings.room = Room::Plants;
        camera = enteringLab();
        walker.stand(camera, groundIn(picture.look));
    }
    else if (place == Start::Glitch)
    {
        app.room = app.settings.room = Room::Plants;
        app.settings.place = glitchPlace;
    }
    else if (place == Start::MoldLab)
    {
        app.room = app.settings.room = Room::Physarum;
    }
    else if (place == Start::Cinema)
    {
        app.cinema.goInside();  // its curtain leads back to the corridor
    }

    // Over everything else, in every room.
    Overlay overlay;
    const auto drawQuestion = [&](int width, int height)
    {
        if (app.askToExit)
        {
            overlay.draw("", "Do you want to exit?", "[enter] exit  [esc] stay", std::max(width, 1), std::max(height, 1));
        }
    };

    // The rooms as we see them, with what is behind an open door.
    const auto drawCorridor = [&](int width, int height, bool hands)
    {
        const Camera& eye = corridor.view();
        const DoorPlace plantsDoor = Corridor::doorPlace(Corridor::Door::LSystems);
        if (const auto area = gapInPicture(eye, plantsDoor, corridor.open(Corridor::Door::LSystems), width, height))
        {
            RenderSettings seen = picture;
            seen.area = area;
            seen.showHands = seen.warping = false;
            seen.black = seen.doorOpen = 0.0f;
            renderer.draw(throughDoor(eye, plantsDoor, labDoorPlace()), seen, width, height);
        }
        app.physarum->drawFrom(eye, Corridor::doorPlace(Corridor::Door::Physarum), corridor.open(Corridor::Door::Physarum), width, height);
        corridor.draw(renderer, width, height, hands);
    };
    const auto drawMoldRoom = [&](int width, int height, bool hands)
    {
        corridor.drawFrom(Corridor::Door::Physarum, app.physarum->view(), PhysarumLab::doorPlace(), app.physarum->doorOpen(), width, height);
        app.physarum->draw(renderer, width, height, hands);
    };
    const auto drawPlants = [&](RenderSettings settings, int width, int height)
    {
        settings.overCorridor = settings.look == Look::Lab && settings.space == Space::Flat && settings.bend == 0.0f && settings.doorOpen > 0.0f;
        if (settings.overCorridor)
        {
            corridor.drawFrom(Corridor::Door::LSystems, camera, labDoorPlace(), settings.doorOpen, width, height);
        }
        renderer.draw(camera, settings, width, height);
    };

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);
        if (app.nextTab)
        {
            panel.nextTab();
            app.nextTab = false;
        }

        if (const auto film = app.physarum ? app.physarum->takeFilm() : std::nullopt)
        {
            app.photos.addVideo(film->path, film->notes);
        }
        app.failing = lights.isFailing();
        if (crossing.isUnderWay() || passage.isUnderWay() || app.failing)
        {
            app.leftSnap = app.rightSnap = app.flip = app.shoot = false;  // one thing at a time
            app.travel.reset();
        }
        if (app.room == Room::Corridor && app.flip && !doorway.isUnderWay())
        {
            app.cinema.flipSwitch(music, app.settings.musicVolume);
        }
        app.flip = app.flip && app.room == Room::Plants;
        // In the cinema everything else stands still, and waits for us.
        if (app.cinema.isUnderWay())
        {
            CinemaVisit::Input visit;
            visit.look = input.look;
            visit.steps = readWalkKeys(window, false);
            visit.steps.run = false;
            visit.steps.gait = app.settings.comfort.gait();
            visit.leftClick = app.leftSnap;
            visit.rightClick = app.rightSnap;
            visit.lock = app.lock;
            visit.unlock = app.unlock;
            visit.wheel = app.wheel;
            visit.askToDelete = app.askToDelete;
            visit.yes = app.yes;
            visit.no = app.no;
            app.leftSnap = app.rightSnap = app.lock = app.unlock = app.askToDelete = app.yes = app.no = false;
            app.photos.update();
            app.cinema.update(visit, input.seconds, music, app.settings.musicVolume);
        }
        app.wheel = 0;
        if (app.cinema.isAway())
        {
            music.setMood(Mood::Velvet);
            music.setVolume(app.settings.music ? app.cinema.loudness() * app.settings.musicVolume : 0.0f);
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            drawTimer.start();
            app.cinema.draw(std::max(width, 1), std::max(height, 1));
            drawTimer.stop();
            comfortView.draw(app.settings.comfort, app.cinema.view(), !app.cinema.isSeated(), input.seconds, std::max(width, 1), std::max(height, 1));
            if (!app.controls.showMenu)
            {
                Menu::ignoreInput();
            }
            else if (panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(), gardener.message(), gardener.failed()))
            {
                gardener.plant(design.plant());  // it grows once we are back
                app.screen.settle();
            }
            drawQuestion(width, height);
            glfwSwapBuffers(window);
            continue;
        }

        if (app.room == Room::Plants && picture.space != Space::Flat)
        {
            app.settings.room = Room::Plants;  // only flat space has a way out
        }
        const bool busy = crossing.isUnderWay() || passage.isUnderWay() || app.cinema.isUnderWay() || app.shooting || app.failing;
        if (!busy && !gesture.isWaiting() && !doorway.isUnderWay() && app.room != app.settings.room)
        {
            doorway.start();
        }
        if (doorway.update(input.seconds))
        {
            const Room before = app.room;
            app.room = app.settings.room;
            if (!app.screenLock.isFree())
            {
                app.screen.stopTyping();
                app.screenLock.drop();
                walker.stand(camera, groundIn(picture.look));
            }
            if (before == Room::Physarum)
            {
                app.physarum->stopFilm();
                app.physarum->switchRadioOff();
            }
            app.leftSnap = app.rightSnap = app.flip = app.shoot = false;
            app.travel.reset();
            if (app.room == Room::Corridor)
            {
                corridor.comeFrom(before == Room::Physarum ? Corridor::Door::Physarum : Corridor::Door::LSystems);
            }
            else if (app.room == Room::Physarum)
            {
                app.physarum->enter();
            }
        }
        if (app.room == Room::Plants || (app.room == Room::Corridor && corridor.open(Corridor::Door::Physarum) <= 0.0f))
        {
            app.physarum->switchOff();
        }
        if (app.room != Room::Plants)
        {
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            width = std::max(width, 1);
            height = std::max(height, 1);
            const float volume = app.settings.musicVolume;
            // Without power it is quiet.
            const bool unplugged = app.cinema.isUnderWay();
            const std::optional<Look> station = app.room == Room::Physarum ? app.physarum->station() : std::nullopt;
            music.setMood(unplugged ? Mood::Velvet : station ? moodOf(*station) : Mood::Room);
            music.setVolume(app.settings.music ? volume * (unplugged ? app.cinema.loudness() : station ? musicShareOf(*station) : 1.0f) : 0.0f);

            if (const Magic magic = gesture.update(input.seconds, app.leftSnap, app.rightSnap, renderer, music, volume); magic != Magic::None)
            {
                snap = magic;
            }
            const bool heard = !gesture.isWaiting();
            PhysarumVisit::Input visit;
            visit.look = input.look;
            visit.steps = readWalkKeys(window, app.controls.jump);
            visit.steps.run = false;
            visit.steps.gait = app.settings.comfort.gait();
            visit.leftSnap = heard && snap == Magic::Grow;
            visit.rightSnap = heard && snap == Magic::Vary;
            snap = heard ? Magic::None : snap;
            app.shooting = shoot.update(input.seconds, renderer, music, volume);
            visit.lock = app.lock;
            visit.unlock = app.unlock;
            visit.tune = app.tune;
            app.tune = 0;
            visit.held = app.shooting;
            if (app.shooting)
            {
                visit.look = glm::dvec2(0.0);
                visit.steps = Walker::Input();
            }
            app.leftSnap = app.rightSnap = app.controls.jump = app.lock = app.unlock = false;
            app.photos.update();
            std::optional<Room> next;
            if (app.room == Room::Physarum)
            {
                app.physarum->update(visit, static_cast<double>(width) / static_cast<double>(height), input.seconds, renderer, music, volume);
                if (app.physarum->wantsToLeave() && !doorway.isUnderWay())
                {
                    next = Room::Corridor;
                    app.physarum->stopFilm();
                    app.physarum->switchRadioOff();
                    corridor.enter(Corridor::Door::Physarum, app.physarum->leave(Corridor::doorPlace(Corridor::Door::Physarum)));
                }
            }
            else
            {
                const bool nearPlants = corridor.isNear(Corridor::Door::LSystems) && !doorway.isUnderWay();
                if (nearPlants)
                {
                    // That door only leads to the lab, wherever the plant was before. It waits for the plant.
                    app.settings.place = labPlace;
                    app.settings.growth = Growth::Tree;
                    app.settings.space = Space::Flat;
                    app.screen.paper = false;
                    app.screen.draw(design, app.settings, std::nullopt, input.seconds, gardener.message(), gardener.failed());
                    terminals.screen = app.screen.picture();
                    renderer.setTerminals(terminals);
                }
                const bool wasReady = plantsReady;
                if (app.settings.place == labPlace && app.settings.growth == Growth::Tree && app.settings.space == Space::Flat)
                {
                    gardener.update(app.settings, !renderer.nextTreesAreReady(), input.seconds, renderer, picture);
                }
                plantsReady = picture.look == Look::Lab && picture.space == Space::Flat;
                if (plantsReady && (!wasReady || renderer.isPreparingTrees()))
                {
                    // Nobody sees this, but every time it makes a little more of the next plant ready.
                    RenderSettings unseen = picture;
                    unseen.showHands = false;
                    renderer.draw(enteringLab(), unseen, 64, 64);
                }
                corridor.setReady(Corridor::Door::LSystems, plantsReady);
                corridor.setReady(Corridor::Door::Physarum, true);
                corridor.update(visit.look, visit.steps, input.seconds, app.cinema, renderer, music, volume);
                if (corridor.open(Corridor::Door::Physarum) > 0.0f)
                {
                    app.physarum->updateFromOutside(input.seconds);
                }
                if (const std::optional<Corridor::Door> goal = corridor.goal(); goal && !doorway.isUnderWay())
                {
                    if (*goal == Corridor::Door::Physarum)
                    {
                        next = Room::Physarum;
                        app.physarum->enter(corridor.leave(*goal, PhysarumLab::doorPlace()));
                    }
                    else
                    {
                        next = Room::Plants;
                        const Visitor visitor = corridor.leave(*goal, labDoorPlace());
                        camera = visitor.camera;
                        walker = visitor.walker;
                        footsteps = visitor.footsteps;
                        labDoor = visitor.door;
                    }
                }
            }
            app.onSwitch = app.room == Room::Corridor && corridor.aimsAtSwitch();
            if (next)
            {
                // We are there at once, and the view stays the same.
                app.room = app.settings.room = *next;
                app.onSwitch = false;
                comfortView.changeRoom();
                if (app.room == Room::Plants)
                {
                    continue;
                }
            }
            if (app.shoot && !app.shooting && !doorway.isUnderWay() && !app.cinema.isUnderWay())
            {
                // As below, and the mold alone if we look at it.
                if (app.room == Room::Physarum && app.physarum->aimsAtMold())
                {
                    app.photos.take(app.physarum->notes(), app.physarum->photoOfMold());
                }
                else if (app.room == Room::Physarum)
                {
                    app.photos.take({std::nullopt, {{"Biome", "Slime mold lab"}}}, takePhoto([&](int wide, int high) { drawMoldRoom(wide, high, false); }, width, height));
                }
                else
                {
                    app.photos.take({std::nullopt, {{"Biome", "Corridor"}}}, takePhoto([&](int wide, int high) { drawCorridor(wide, high, false); }, width, height));
                }
                shoot.start(renderer);
                app.shooting = true;
            }
            app.shoot = false;
            drawTimer.start();
            if (app.room == Room::Physarum)
            {
                drawMoldRoom(width, height, true);
            }
            else
            {
                drawCorridor(width, height, true);
            }
            const bool inMoldRoom = app.room == Room::Physarum;
            const bool watching = inMoldRoom && (app.physarum->aims() || app.physarum->watches());
            comfortView.draw(app.settings.comfort, inMoldRoom ? app.physarum->view() : corridor.view(), !watching && !app.shooting, input.seconds, width, height);
            renderer.darken(std::max(doorway.black(), app.room == Room::Corridor ? corridor.black() : 0.0f), width, height);
            drawTimer.stop();
            if (!app.controls.showMenu)
            {
                Menu::ignoreInput();
            }
            else if (panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(), gardener.message(), gardener.failed()))
            {
                gardener.plant(design.plant());  // it grows once we are back
                app.screen.settle();
            }
            drawQuestion(width, height);
            glfwSwapBuffers(window);
            continue;
        }

        const Magic magic = gesture.update(input.seconds, app.leftSnap, app.rightSnap, renderer, music, app.settings.musicVolume);
        app.leftSnap = app.rightSnap = false;
        if (magic == Magic::Grow && app.screen.again && !app.screen.changed && !app.screen.surprise)
        {
            // Exactly the plant on the photo.
            if (app.settings.growth == Growth::Tree)
            {
                app.settings.space = app.screen.again->space;
            }
            gardener.plant(design.plant());
            app.screen.settle();
        }
        else if (apply(magic, design, app.screen, app.settings))
        {
            gardener.plant(design.plant());
            app.screen.settle();
            if (magic == Magic::ChangeSpace && app.settings.space != picture.space)
            {
                crossing.start(app.settings.space, gesture.timeLeft());
                gesture.beSilent();
            }
        }
        app.photos.update();
        app.shooting = shoot.update(input.seconds, renderer, music, app.settings.musicVolume);
        if (app.travel)
        {
            if (placeLooks[*app.travel] != picture.look && !gesture.isWaiting())
            {
                passage.start(*app.travel, camera, picture, music, app.settings.musicVolume);
                const Look goal = placeLooks[*app.travel];
                renderer.prepare(goal, plantPlaces(goal), picture.space);
                walker.stand(camera, groundIn(picture.look));
            }
            app.travel.reset();
        }
        if (const std::optional<int> place = passage.update(input.seconds, music))
        {
            app.settings.place = *place;
        }
        if (app.flip && !passage.isUnderWay() && !gesture.isWaiting())
        {
            lights.pull(picture.look == Look::Dark, renderer, music, app.settings.musicVolume);
        }
        app.flip = false;
        if (lights.update(input.seconds, app.settings, picture, terminals, music, app.settings.musicVolume))
        {
            // Back to where we see the whole plant.
            camera = Camera(camera.geometry(), entrance, 0.0);
            walker.stand(camera, groundIn(Look::Dark));
        }
        const double slowly = input.seconds * lights.pace();
        vanishing.update(input.seconds, app.settings.showTerminal, music, app.settings.musicVolume, picture.showTerminals);
        gardener.update(app.settings, gesture.isWaiting() || app.shooting || crossing.holdsPlant() || lights.isFailing(), input.seconds, renderer, picture);
        crossing.update(input.seconds, gardener.failed(), renderer, music, app.settings.musicVolume, picture);
        if (camera.geometry() != geometryOf(picture.space))
        {
            camera.setGeometry(geometryOf(picture.space));
        }
        music.setMood(moodOf(picture.look));
        music.setVolume(app.settings.music ? app.settings.musicVolume * musicShareOf(picture.look) : 0.0f);

        const bool held = app.shooting || lights.holdsUs() || passage.isUnderWay();
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);
        const double aspect = static_cast<double>(width) / static_cast<double>(height);

        // F takes us to the screen, and Esc back. If the computer is gone, or in another place, we stand before it again.
        const Tree computerPlace = terminalPlace(picture.look);
        const bool canLock = picture.showTerminals && !passage.isUnderWay() && !crossing.isUnderWay() && !lights.isFailing();
        if (!app.screenLock.isFree() && (!canLock || !app.screenLock.fits(camera, computerPlace)))
        {
            app.screen.stopTyping();
            app.screenLock.drop();
            walker.stand(camera, groundIn(picture.look));
        }
        else if (app.unlock && app.screenLock.isInside())
        {
            app.screen.stopTyping();
            app.screenLock.leave();
        }
        else if (app.lock && canLock && !held && (looksAtTerminal(camera, computerPlace) || !app.screenLock.isFree()))
        {
            app.screenLock.enter(camera, computerPlace);
        }
        app.lock = app.unlock = false;
        const bool locked = !app.screenLock.isFree();
        app.screenLock.update(camera, held ? glm::dvec2(0.0) : input.look, aspect, input.seconds);

        const glm::dvec2 look = held || locked ? glm::dvec2(0.0) : input.look;
        camera.turn(look.x, look.y);
        lights.turnUs(camera, terminalPlace(picture.look), input.seconds);
        Walker::Input steps = app.screen.isTyping() || held || locked ? Walker::Input() : readWalkKeys(window, app.controls.jump);
        steps.run = false;  // only walking here
        steps.gait = app.settings.comfort.gait();
        if (!passage.isUnderWay() && !locked)
        {
            walker.update(camera, steps, groundIn(picture.look), slowly);
        }
        if (picture.look == Look::Lab && !held && !locked)
        {
            const bool usable = picture.space == Space::Flat && !lights.isFailing() && !crossing.isUnderWay();
            labDoor.update(usable && isNearLabDoor(camera), input.seconds);
            stayInLab(camera, usable ? labDoor.open() : 0.0f);
            if (isThroughLabDoor(camera) && !doorway.isUnderWay())
            {
                corridor.enter(Corridor::Door::LSystems, {throughDoor(camera, labDoorPlace(), Corridor::doorPlace(Corridor::Door::LSystems)), walker, footsteps, labDoor});
                camera = enteringLab();  // for when the menu leads back here
                walker.stand(camera, groundIn(Look::Lab));
                labDoor = AutoDoor();
                app.room = app.settings.room = Room::Corridor;
                comfortView.changeRoom();
                continue;
            }
            if (picture.showTerminals)
            {
                const glm::vec3 computer = terminalPlace(picture.look).position;
                camera.stayOutside({computer.x, computer.z}, 0.75);
            }
        }
        if (picture.look == Look::Moon)
        {
            for (const MoonStone& stone : moonStones())
            {
                camera.stayOutside(glm::dvec2(stone.middle), static_cast<double>(roomFor(stone)));
            }
            camera.stayWithin(static_cast<double>(moonReach));
        }
        if (picture.look == Look::Mountain)
        {
            for (const MountainObstacle& obstacle : mountainObstacles())
            {
                camera.stayOutside(glm::dvec2(obstacle.middle), static_cast<double>(obstacle.room));
            }
            camera.stayWithin(static_cast<double>(mountainReach));
        }
        app.controls.jump = false;
        picture.black = doorway.black();
        picture.doorOpen = labDoor.open();
        passage.show(camera, aspect, picture, terminals, app.screen, music, app.settings.musicVolume);
        if (app.travelling && !passage.isUnderWay())
        {
            walker.stand(camera, groundIn(picture.look));  // the ground is not as high as where we came from
        }
        app.travelling = passage.isUnderWay();
        Motion motion = locked ? Motion() : walker.motion();
        footsteps.update(motion, slowly, groundOf(picture.look), music, app.settings.musicVolume);
        picture.showHands = app.screenLock.share() < 0.5f || app.shooting;
        terminals.nearScreen = app.screenLock.share();
        motion.lowered = app.nearKeys || passage.isUnderWay() ? 1.0f : 0.0f;
        renderer.moveHands(motion, glm::vec2(look), static_cast<float>(slowly));

        std::optional<glm::vec2> aim;
        int key = -1;  // as in onKey
        const bool dark = picture.look == Look::Dark;
        app.onSwitch = dark && !locked && aimsAtCord(camera, cordPlace());
        if (locked)
        {
            aim = app.screenLock.pointer();
        }
        else if (!passage.isUnderWay() && picture.showTerminals && !app.shooting && !lights.isFailing())
        {
            const Tree terminal = terminalPlace(picture.look);
            aim = aimAtTerminal(camera, terminal);
            key = dark ? -1 : aimsAtKey(camera, terminal).value_or(-1);  // in the dark it has none
            app.onSwitch = app.onSwitch || (picture.look == Look::Lab && aimsAtCable(camera, terminal));
            const bool onScreen = aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f;
            const bool thereAlready = key >= 0 && placeLooks[key] == picture.look && key != labPlace;  // the key of the lab leads on from there
            if (onScreen || thereAlready)
            {
                key = -1;  // the screen comes first
            }
        }
        app.onKey = key >= 0 ? std::optional(key) : std::nullopt;
        app.nearKeys = locked || (aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f);
        app.aiming = locked || (aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 1.1f && key < 0);
        const float quickly = 1.0f - std::exp(-14.0f * static_cast<float>(input.seconds));
        for (std::size_t i = 0; i < terminals.keys.size(); ++i)
        {
            terminals.keys[i] += ((key == static_cast<int>(i) ? 1.0f : 0.0f) - terminals.keys[i]) * quickly;
        }

        terminals.cable += ((app.onSwitch && !dark && !lights.isFailing() ? 1.0f : 0.0f) - terminals.cable) * quickly;

        // The cord is there before the mold glows, so that you know the way out.
        const float cordGlow = dark ? (app.onSwitch ? 1.0f : 0.35f) * picture.terminalGlow : 0.0f;
        picture.cordGlow += (cordGlow - picture.cordGlow) * quickly;
        app.screen.paper = picture.look == Look::Mountain || picture.look == Look::Pretty;
        app.screen.draw(design, app.settings, aim, slowly, gardener.message(), gardener.failed(), app.screenLock.isInside());
        terminals.screen = app.screen.picture();
        renderer.setTerminals(terminals);
        if (app.screen.pressed)
        {
            music.playKey(*app.screen.pressed, app.settings.musicVolume);
            app.screen.pressed.reset();
        }

        if (app.shoot && !passage.isUnderWay())
        {
            // The world as we see it now, but without our hands. The camera comes out afterwards.
            RenderSettings photo = picture;
            photo.showHands = false;
            photo.warping = false;  // that needs pictures of the window
            app.photos.take({gardener.shown(), {}}, takePhoto([&](int wide, int high) { drawPlants(photo, wide, high); }, width, height));
            shoot.start(renderer);
            app.shooting = true;
        }
        app.shoot = false;
        drawTimer.start();
        drawPlants(picture, width, height);
        drawTimer.stop();

        // The computer's screen has a pointer in the same place.
        const bool showDot = !app.aiming && !app.shooting && !passage.isUnderWay();
        comfortView.draw(app.settings.comfort, camera, showDot, input.seconds, width, height);
        if (!app.controls.showMenu)
        {
            Menu::ignoreInput();
        }
        else if (panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(), gardener.message(), gardener.failed()))
        {
            gardener.plant(design.plant());
            app.screen.settle();
        }
        drawQuestion(width, height);
        glfwSwapBuffers(window);
    }
}

int main(int argumentCount, char** arguments)
{
    const std::string_view word = argumentCount > 1 ? arguments[1] : "";
    const bool known = word.empty() || word == "lab1" || word == "lab2" || word == "cinema" || word == "glitch";
    if (argumentCount > 2 || !known)
    {
        std::fprintf(stderr, "usage: plants [lab1 | lab2 | cinema | glitch]\n");
        return 1;
    }
    const Start place = word == "lab1" ? Start::PlantsLab : word == "lab2" ? Start::MoldLab : word == "cinema" ? Start::Cinema : word == "glitch" ? Start::Glitch : Start::Corridor;
    return runInWindow("plants", [place](GLFWwindow* window)
    {
        run(window, place);
    });
}
