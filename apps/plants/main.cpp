// A corridor with two labs. In one of them grows a plant from rules, and in the other one a slime mold.
//
//     ./run-nvidia.sh plants [flat]
//
// The doors open by themselves, but that of the lab stays shut while space is curved. The terminal beside the plant shows its rules. Look at its screen to change them with the
// mouse and the keyboard, and click anywhere else to grow the result, or with the right button
// for another one like it. Both buttons together change between flat and hyperbolic space. W, A,
// S and D walk, and C makes the terminal vanish. Tab opens a menu with everything there is, for
// debugging. The mouse wheel or Print Screen takes a photo, which the terminal can show later on.
//
// The small coloured keys on the terminal lead to other places. The switch beside the lab's door turns
// the light off, and a cord in the dark turns it on again.
//
// In the lab, and only in flat space, pulling the cable at the back of the terminal turns everything off, and then there is a
// curtain where the door was. It leads to a cinema that shows all photos. Click the seat under the
// lamp to sit down. Our view then rests on the photo, and the middle button frees it or
// brings it back. The left and right buttons and the wheel change the photo, and walking
// stands up again. The gap in the curtain behind you leads back.
//
// The slime mold grows on a big screen. Choose one on the computer there. The left
// button lets it grow, or pause, and the right one starts it again. Turn the wheel up or press it while you look at the
// big screen, and it fills the view; the other way, or a step, leads back.

#include "engine/core/draw_target.hpp"
#include "engine/engine.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/moon.hpp"
#include "engine/objects/mountain.hpp"
#include "engine/objects/terminal.hpp"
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
#include "steps.hpp"
#include "settings.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>

using namespace engine;

// What a snap of the fingers does to the plant.
enum class Magic
{
    None,
    Grow,        // what the terminal says, exactly
    Vary,        // the same rules, but with some chance
    ChangeSpace  // flat or hyperbolic
};

// What the callbacks can reach.
struct App
{
    Settings settings;
    Controls controls;
    Photos photos{PROJECT_FOLDER "/recordings"};
    Screen screen{photos};
    bool aiming = false;         // we look at the terminal's screen
    bool nearKeys = false;       // or anywhere at the terminal
    std::optional<int> onKey;    // or at one of its coloured keys, see placeLooks
    bool onSwitch = false;       // or at the light switch in the lab, or the cord in the dark
    bool onCable = false;        // or at the cable behind the terminal
    bool unplug = false;         // which was pulled since the last frame
    CinemaVisit cinema{photos};
    int wheel = 0;               // how far it was turned since the last frame, only for the cinema
    std::unique_ptr<PhysarumVisit> physarum;  // made when we first go there
    Room room = Room::Corridor;  // where we are now; the settings say where we want to be
    int zoom = 0;                // see PhysarumVisit::Input
    bool flip = false;           // which was pressed since the last frame
    std::optional<int> travel;   // to one of placeLooks
    bool travelling = false;     // and nothing else can be done meanwhile
    bool leftSnap = false;       // a mouse button went down for the plant since the last frame
    bool rightSnap = false;
    bool middleClick = false;    // the same, but only for the cinema
    bool shoot = false;          // so did the wheel, for a photo
    bool shooting = false;       // the camera is out, and nothing else can be done
};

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
    const bool busy = app.shooting || app.travelling || (app.cinema.isUnderWay() && key != GLFW_KEY_TAB);
    if (busy && action != GLFW_RELEASE && key != GLFW_KEY_ESCAPE)
    {
        return;
    }
    if (app.room != Room::Plants && key != GLFW_KEY_TAB && key != GLFW_KEY_ESCAPE)
    {
        return;
    }
    if (key == GLFW_KEY_PRINT_SCREEN && action == GLFW_PRESS)
    {
        app.shoot = app.controls.steering;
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
    case GLFW_KEY_TAB:
        app.controls.onKey(window, key, app.settings);
        break;
    case GLFW_KEY_ESCAPE:
        // The menu is only for debugging here, so do not show it first.
        glfwSetWindowShouldClose(window, GLFW_TRUE);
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
    if (down && app.shooting)
    {
        return;
    }
    if (down && app.controls.steering)
    {
        if (app.room != Room::Plants)
        {
            if (left && app.room == Room::Physarum && app.physarum->aims())
            {
                app.physarum->onMouseButton(true);
            }
            else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
            {
                app.zoom = 2;
            }
            else
            {
                app.leftSnap = app.leftSnap || left;
                app.rightSnap = app.rightSnap || button == GLFW_MOUSE_BUTTON_RIGHT;
            }
        }
        else if (app.cinema.isUnderWay() && left && app.onCable)
        {
            app.unplug = true;  // or plug it in again
        }
        else if (app.cinema.isUnderWay())
        {
            app.leftSnap = app.leftSnap || left;
            app.rightSnap = app.rightSnap || button == GLFW_MOUSE_BUTTON_RIGHT;
            app.middleClick = app.middleClick || button == GLFW_MOUSE_BUTTON_MIDDLE;
        }
        else if (button == GLFW_MOUSE_BUTTON_MIDDLE)
        {
            app.shoot = true;
        }
        else if (left && app.aiming)
        {
            app.screen.onMouseButton(true);
        }
        else if (left && app.onKey)
        {
            app.travel = app.onKey;
        }
        else if (left && app.onCable)
        {
            app.unplug = true;
        }
        else if (left && app.onSwitch)
        {
            app.flip = true;
        }
        else if (!app.nearKeys && !app.onSwitch && !app.onKey && !app.onCable && (left || button == GLFW_MOUSE_BUTTON_RIGHT))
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
    if (app.controls.steering && app.room == Room::Physarum && up != 0.0)
    {
        app.zoom = up > 0.0 ? 1 : -1;
    }
    else if (app.controls.steering && app.cinema.isUnderWay() && up != 0.0)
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

// The light in the lab. Its switch leads into the dark, where the plant is mold, and the cord
// there leads back.
class Lights
{
public:
    void flip(Music& music, float volume)
    {
        if (left <= 0.0)
        {
            music.playSwitch(volume);
            left = Music::delay;
        }
    }

    // Returns whether the light went off just now.
    bool update(double seconds, Settings& settings, RenderSettings& picture)
    {
        const bool dark = picture.look == Look::Dark;
        bool wentOff = false;
        const bool wasBlack = goingOff;
        goingOff = false;
        if (left > 0.0 || wasBlack)
        {
            left -= seconds;
            if (left <= 0.0 && !dark && !wasBlack)
            {
                // Making the dark can take a moment, so the picture is black one frame earlier.
                goingOff = true;
            }
            else if (left <= 0.0)
            {
                settings.growth = dark ? Growth::Tree : Growth::Mold;
                settings.place = labPlace;
                starting = dark;
                sinceStart = 0.0;
                wentOff = !dark;
            }
        }

        // The cord goes down with our hand, and swings back.
        const double goal = dark && left > 0.0 ? 0.16 : 0.0;
        pull += (goal - pull) * (1.0 - std::exp(-(goal > 0.0 ? 22.0 : 7.0) * seconds));
        picture.cordPull = static_cast<float>(pull);

        // Old lamps flicker twice before they burn. They wait until the plant is there.
        if (starting && !dark)
        {
            sinceStart += std::min(seconds, 0.05);
            starting = sinceStart < 0.50;
        }
        picture.blackout = goingOff || (starting && !dark && (sinceStart < 0.05 || (sinceStart > 0.11 && sinceStart < 0.27) || (sinceStart > 0.33 && sinceStart < 0.46)));
        return wentOff;
    }

private:
    double left = 0.0;  // seconds until the click is heard
    double pull = 0.0;
    double sinceStart = 0.0;
    bool starting = false;
    bool goingOff = false;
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
static Picture takePhoto(Renderer& renderer, const Camera& camera, RenderSettings settings, int width, int height)
{
    const int leastHeight = 1440;
    const int photoHeight = std::max(height, leastHeight);
    const int photoWidth = static_cast<int>(std::lround(static_cast<double>(photoHeight) * width / height));
    settings.warping = false;  // that needs pictures of the window
    try
    {
        LargePicture large(photoWidth, photoHeight);
        renderer.draw(camera, settings, large.drawWidth(), large.drawHeight());
        return large.read();
    }
    catch (const std::runtime_error& error)
    {
        std::fprintf(stderr, "a photo as large as the window: %s\n", error.what());
    }
    renderer.draw(camera, settings, width, height);
    return readScreen(width, height);
}

static void run(GLFWwindow* window, const LSystem& start)
{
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
    bool throughDoor = false;  // and not by the menu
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

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);

        if (crossing.isUnderWay() || passage.isUnderWay())
        {
            app.leftSnap = app.rightSnap = app.flip = app.shoot = app.unplug = false;  // one thing at a time
            app.travel.reset();
        }
        // In the cinema everything else stands still, and waits for us.
        if (app.unplug && !passage.isUnderWay() && !gesture.isWaiting())
        {
            app.cinema.pullCable(music, app.settings.musicVolume);
            app.leftSnap = app.rightSnap = app.middleClick = false;
        }
        app.unplug = false;
        if (app.cinema.isUnderWay())
        {
            CinemaVisit::Input visit;
            visit.look = input.look;
            visit.steps = readWalkKeys(window, false);
            visit.steps.run = false;
            visit.steps.gait = app.settings.comfort.gait();
            visit.leftClick = app.leftSnap;
            visit.rightClick = app.rightSnap;
            visit.middleClick = app.middleClick;
            visit.wheel = app.wheel;
            app.leftSnap = app.rightSnap = app.middleClick = false;
            app.photos.update();
            app.cinema.update(visit, input.seconds, music, app.settings.musicVolume);
            app.onCable = app.onCable && !app.cinema.isAway();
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
                app.screen.changed = false;
            }
            glfwSwapBuffers(window);
            continue;
        }

        if (app.room == Room::Plants && picture.space != Space::Flat)
        {
            app.settings.room = Room::Plants;  // only flat space has a way out
        }
        const bool busy = crossing.isUnderWay() || passage.isUnderWay() || app.cinema.isUnderWay() || app.shooting;
        if (!busy && !gesture.isWaiting() && !doorway.isUnderWay() && app.room != app.settings.room)
        {
            doorway.start();
        }
        const bool plantsReady = !throughDoor || (picture.look == placeLooks[labPlace] && picture.space == Space::Flat);
        if (doorway.update(input.seconds, app.room != Room::Plants || plantsReady))
        {
            const Room before = app.room;
            app.room = app.settings.room;
            if (isThroughLabDoor(camera))
            {
                camera = enteringLab();  // for when the menu leads back there
                walker.stand(camera, groundIn(Look::Lab));
            }
            app.leftSnap = app.rightSnap = app.flip = app.shoot = false;
            app.travel.reset();
            if (app.room == Room::Corridor)
            {
                corridor.comeFrom(before == Room::Physarum ? Corridor::Door::Physarum : Corridor::Door::LSystems);
            }
            else if (app.room == Room::Physarum && !app.physarum)
            {
                app.physarum = std::make_unique<PhysarumVisit>();
            }
            else if (app.room == Room::Physarum)
            {
                app.physarum->enter();
            }
            else if (throughDoor)
            {
                // That door only leads to the lab, wherever the plant was before.
                app.settings.place = labPlace;
                app.settings.growth = Growth::Tree;
                app.settings.space = Space::Flat;
            }
        }
        if (!doorway.isUnderWay())
        {
            throughDoor = false;
        }
        if (app.room != Room::Plants)
        {
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            width = std::max(width, 1);
            height = std::max(height, 1);
            const float volume = app.settings.musicVolume;
            music.setMood(Mood::Room);
            music.setVolume(app.settings.music ? volume : 0.0f);

            if (const Magic magic = gesture.update(input.seconds, app.leftSnap, app.rightSnap, renderer, music, volume); magic != Magic::None)
            {
                snap = magic;
            }
            const bool heard = !gesture.isWaiting();
            PhysarumVisit::Input visit;
            visit.look = input.look;
            visit.steps = readWalkKeys(window, app.controls.jump);
            visit.steps.run = false;
            visit.leftSnap = heard && snap == Magic::Grow;
            visit.rightSnap = heard && snap == Magic::Vary;
            snap = heard ? Magic::None : snap;
            visit.zoom = app.zoom;
            app.leftSnap = app.rightSnap = app.controls.jump = false;
            app.zoom = 0;
            app.photos.update();
            std::optional<Room> next;
            if (app.room == Room::Physarum)
            {
                app.physarum->update(visit, static_cast<double>(width) / static_cast<double>(height), input.seconds, renderer, music, volume);
                next = app.physarum->wantsToLeave() ? std::optional(Room::Corridor) : std::nullopt;
            }
            else
            {
                corridor.update(visit.look, visit.steps, input.seconds, renderer, music, volume);
                if (const std::optional<Corridor::Door> goal = corridor.goal())
                {
                    next = *goal == Corridor::Door::Physarum ? Room::Physarum : Room::Plants;
                }
            }
            if (next && !doorway.isUnderWay())
            {
                app.settings.room = *next;
                throughDoor = true;
            }
            drawTimer.start();
            if (app.room == Room::Physarum)
            {
                app.physarum->draw(renderer, width, height);
            }
            else
            {
                corridor.draw(renderer, width, height);
            }
            renderer.darken(doorway.black(), width, height);
            drawTimer.stop();
            if (!app.controls.showMenu)
            {
                Menu::ignoreInput();
            }
            else if (panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(), gardener.message(), gardener.failed()))
            {
                gardener.plant(design.plant());  // it grows once we are back
                app.screen.changed = false;
            }
            glfwSwapBuffers(window);
            continue;
        }

        const Magic magic = gesture.update(input.seconds, app.leftSnap, app.rightSnap, renderer, music, app.settings.musicVolume);
        app.leftSnap = app.rightSnap = false;
        if (apply(magic, design, app.screen, app.settings))
        {
            gardener.plant(design.plant());
            app.screen.changed = false;
            if (magic == Magic::ChangeSpace && app.settings.space != picture.space)
            {
                crossing.start(app.settings.space, gesture.timeLeft());
                gesture.beSilent();
            }
        }
        app.photos.update();
        if (app.screen.again)
        {
            design.restore(app.screen.again->system, app.settings);
            if (app.settings.growth == Growth::Tree)
            {
                app.settings.space = app.screen.again->space;
            }
            gardener.plant(design.plant());
            app.screen.again.reset();
            app.screen.surprise = app.screen.changed = false;
        }
        app.shooting = shoot.update(input.seconds, renderer, music, app.settings.musicVolume);
        if (app.travel)
        {
            if (placeLooks[*app.travel] != picture.look && !gesture.isWaiting() && !app.cinema.isUnderWay())
            {
                passage.start(*app.travel, camera, picture, music, app.settings.musicVolume);
                renderer.prepare(placeLooks[*app.travel]);
                walker.stand(camera, groundIn(picture.look));
            }
            app.travel.reset();
        }
        if (const std::optional<int> place = passage.update(input.seconds, music))
        {
            app.settings.place = *place;
        }
        if (app.cinema.hasComeBack())
        {
            camera = leavingCurtain(CinemaVisit::curtainIn(camera.geometry()), camera.geometry(), 1.3);
            walker.stand(camera, groundIn(picture.look));
        }
        const bool unplugged = app.cinema.isUnderWay();
        if (app.flip && !passage.isUnderWay())
        {
            lights.flip(music, app.settings.musicVolume);
        }
        app.flip = false;
        if (lights.update(input.seconds, app.settings, picture))
        {
            // Back to where we see the whole plant.
            camera = Camera(camera.geometry(), entrance, 0.0);
            walker.stand(camera, groundIn(Look::Dark));
        }
        vanishing.update(input.seconds, app.settings.showTerminal, music, app.settings.musicVolume, picture.showTerminals);
        if (!unplugged)
        {
            // Without power nothing changes here, so the way to the cinema stays in the flat lab. What
            // was chosen in the menu meanwhile comes with the light.
            gardener.update(app.settings, gesture.isWaiting() || app.shooting || crossing.holdsPlant(), input.seconds, renderer, picture);
        }
        crossing.update(input.seconds, gardener.failed(), renderer, music, app.settings.musicVolume, picture);
        if (camera.geometry() != geometryOf(picture.space))
        {
            camera.setGeometry(geometryOf(picture.space));
        }
        // Without power it is quiet.
        music.setMood(unplugged ? Mood::Velvet : moodOf(picture.look));
        music.setVolume(app.settings.music ? app.settings.musicVolume * (unplugged ? app.cinema.loudness() : musicShareOf(picture.look)) : 0.0f);

        const bool held = app.shooting || app.cinema.holdsUs() || passage.isUnderWay();
        const glm::dvec2 look = held ? glm::dvec2(0.0) : input.look;
        camera.turn(look.x, look.y);
        app.cinema.turnUs(camera, terminalPlace(picture.look), input.seconds);
        Walker::Input steps = app.screen.isTyping() || held ? Walker::Input() : readWalkKeys(window, app.controls.jump);
        steps.run = false;  // only walking here
        steps.gait = app.settings.comfort.gait();
        if (!passage.isUnderWay())
        {
            walker.update(camera, steps, groundIn(picture.look), input.seconds);
        }
        if (picture.look == Look::Lab && !held)
        {
            const bool usable = picture.space == Space::Flat && !unplugged && !crossing.isUnderWay();
            labDoor.update(usable && isNearLabDoor(camera), input.seconds);
            stayInLab(camera, usable ? labDoor.open() : 0.0f);
            if (isThroughLabDoor(camera) && !doorway.isUnderWay())
            {
                app.settings.room = Room::Corridor;
                throughDoor = true;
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
        if (throughDoor && doorway.isInside())
        {
            camera = enteringLab();
            camera.setGeometry(geometryOf(picture.space));
            walker.stand(camera, groundIn(picture.look));
        }
        app.controls.jump = false;
        app.cinema.showIn(picture, camera, input.seconds);
        picture.black = std::max(picture.black, doorway.black());
        picture.doorOpen = labDoor.open();
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);
        passage.show(camera, static_cast<double>(width) / static_cast<double>(height), picture, terminals, app.screen, music, app.settings.musicVolume);
        if (app.travelling && !passage.isUnderWay())
        {
            walker.stand(camera, groundIn(picture.look));  // the ground is not as high as where we came from
        }
        app.travelling = passage.isUnderWay();
        Motion motion = walker.motion();
        footsteps.update(motion, input.seconds, groundOf(picture.look), music, app.settings.musicVolume);
        motion.lowered = app.nearKeys || passage.isUnderWay() ? 1.0f : 0.0f;
        renderer.moveHands(motion, glm::vec2(look), static_cast<float>(input.seconds));

        std::optional<glm::vec2> aim;
        app.onKey.reset();
        app.onCable = false;
        const bool dark = picture.look == Look::Dark;
        app.onSwitch = unplugged ? false : dark ? aimsAtCord(camera, cordPlace()) : picture.look == Look::Lab && aimsAtSwitch(camera);
        if (!passage.isUnderWay() && picture.showTerminals && !app.shooting)
        {
            const Tree terminal = terminalPlace(picture.look);
            aim = unplugged ? std::nullopt : aimAtTerminal(camera, terminal);
            app.onKey = dark || unplugged ? std::nullopt : aimsAtKey(camera, terminal);  // in the dark it has none
            const bool onScreen = aim && aim->x > 0.0f && aim->x < 1.0f && aim->y > 0.0f && aim->y < 1.0f;
            if (app.onKey && (onScreen || placeLooks[*app.onKey] == picture.look))
            {
                app.onKey.reset();  // the screen comes first, or we are there already
            }
            app.onCable = picture.look == Look::Lab && picture.space == Space::Flat && aimsAtCable(camera, terminal);  // the cinema is only in flat space
        }
        app.nearKeys = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f;
        app.aiming = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 1.1f && !app.onKey;
        const float quickly = 1.0f - std::exp(-14.0f * static_cast<float>(input.seconds));
        for (std::size_t i = 0; i < terminals.keys.size(); ++i)
        {
            terminals.keys[i] += ((app.onKey == static_cast<int>(i) ? 1.0f : 0.0f) - terminals.keys[i]) * quickly;
        }
        terminals.cable += ((!app.onCable ? 0.0f : unplugged ? 0.2f : 1.0f) - terminals.cable) * quickly;
        picture.switchGlow += ((app.onSwitch ? 1.0f : 0.0f) - picture.switchGlow) * quickly;

        // The cord is there before the mold glows, so that you know the way out.
        const float cordGlow = dark ? (app.onSwitch ? 1.0f : 0.35f) * picture.terminalGlow : 0.0f;
        picture.cordGlow += (cordGlow - picture.cordGlow) * quickly;
        app.screen.paper = picture.look == Look::Mountain || picture.look == Look::Pretty;
        app.screen.draw(design, app.settings, aim, input.seconds, gardener.message(), gardener.failed());
        terminals.screen = app.cinema.hasPower() ? app.screen.picture() : 0;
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
            app.photos.take(gardener.shown(), takePhoto(renderer, camera, photo, width, height));
            shoot.start(renderer);
            app.shooting = true;
        }
        app.shoot = false;
        drawTimer.start();
        renderer.draw(camera, picture, width, height);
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
            app.screen.changed = false;
        }
        glfwSwapBuffers(window);
    }
}

int main(int argumentCount, char** arguments)
{
    const bool flat = argumentCount > 1 && std::strcmp(arguments[1], "flat") == 0;
    return runInWindow("plants", [flat](GLFWwindow* window)
    {
        run(window, flat ? flatPlant() : roundPlant());
    });
}
