// Walk around a plant that grows from rules.
//
//     ./run-nvidia.sh plants [flat]
//
// The terminal beside the plant shows its rules. Look at its screen to change them with the
// mouse and the keyboard, and click anywhere else to grow the result, or with the right button
// for another one like it. Both buttons together change between flat and hyperbolic space. W, A,
// S and D walk, and C makes the terminal vanish. Tab opens a menu with everything there is, for
// debugging. The mouse wheel or Print Screen takes a photo, which the terminal can show later on.
//
// A violet key on the terminal leads to the next place. The switch beside the lab's door turns
// the light off, and a cord in the dark turns it on again.
//
// In the lab, and only in flat space, pulling the cable at the back of the terminal turns everything off, and then there is a
// curtain where the door was. It leads to a cinema that shows all photos. Click the seat under the
// lamp to sit down. Our view then rests on the photo, and the middle button frees it or
// brings it back. The left and right buttons and the wheel change the photo, and walking
// stands up again. The gap in the curtain behind you leads back.

#include "engine/engine.hpp"
#include "engine/objects/cave.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/moon.hpp"
#include "engine/objects/terminal.hpp"
#include "cinema_visit.hpp"
#include "design.hpp"
#include "gardener.hpp"
#include "panel.hpp"
#include "plants.hpp"
#include "screen.hpp"
#include "settings.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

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
    bool onButton = false;       // or at its violet button
    bool onSwitch = false;       // or at the light switch in the lab, or the cord in the dark
    bool onCable = false;        // or at the cable behind the terminal
    bool unplug = false;         // which was pulled since the last frame
    CinemaVisit cinema{photos};
    int wheel = 0;               // how far it was turned since the last frame, only for the cinema
    bool flip = false;           // which was pressed since the last frame
    bool travel = false;         // we want to go to the next place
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
    const bool busy = app.shooting || (app.cinema.isUnderWay() && key != GLFW_KEY_TAB);
    if (busy && action != GLFW_RELEASE && key != GLFW_KEY_ESCAPE)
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
    }
    if (down && app.shooting)
    {
        return;
    }
    if (down && app.controls.steering)
    {
        if (app.cinema.isUnderWay() && left && app.onCable)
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
        else if (left && app.onButton)
        {
            app.travel = true;
        }
        else if (left && app.onCable)
        {
            app.unplug = true;
        }
        else if (left && app.onSwitch)
        {
            app.flip = true;
        }
        else if (!app.nearKeys && !app.onSwitch && !app.onButton && !app.onCable && (left || button == GLFW_MOUSE_BUTTON_RIGHT))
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
            if (leftHand)
            {
                music.playSnap(volume);
            }
            if (rightHand)
            {
                music.playDeepSnap(volume);
            }
            leftHand = rightHand = decided = false;
        }
        return Magic::None;
    }

    bool isWaiting() const
    {
        return left > 0.0;
    }

private:
    static constexpr double timeForBoth = 0.17;  // seconds in which the other button can follow

    double left = 0.0;  // seconds until it takes effect
    double undecided = 0.0;
    bool leftHand = false;  // these snap, and are not heard yet
    bool rightHand = false;
    bool decided = false;
};

// The way to the next place: a click, and the terminal and the music are dead. Then white light
// closes in until nothing else is left, and behind it the place changes.
class Passage
{
public:
    void start(Music& music, float volume)
    {
        if (!isOn)
        {
            music.playPassage(volume);
            isOn = true;
            changed = false;
            time = 0.0;
        }
    }

    // Returns whether to change the place now.
    bool update(double seconds)
    {
        if (!isOn)
        {
            return false;
        }

        // Making the new place can take a moment, so the first picture of it does not count.
        time += std::min(seconds, 0.05);
        isOn = time < allWhite + stayWhite + timeToClear;
        const bool now = !changed && time > allWhite + 0.05;
        changed = changed || now;
        return now;
    }

    // The terminal is off from the click until we can see it in the new place.
    bool hasPower() const
    {
        return !isOn || time < Music::delay || time > allWhite + stayWhite + 0.7 * timeToClear;
    }

    bool isUnderWay() const
    {
        return isOn;
    }

    float white() const
    {
        if (!isOn)
        {
            return 0.0f;
        }
        const double rise = std::clamp((time - silence) / (allWhite - silence), 0.0, 1.0);
        const double clear = std::clamp((time - allWhite - stayWhite) / timeToClear, 0.0, 1.0);
        return static_cast<float>(rise * rise * (1.0 - glm::smoothstep(0.0, 1.0, clear)));
    }

private:
    // Seconds.
    static constexpr double silence = Music::timeToRing + Music::delay;
    static constexpr double allWhite = Music::timeToWhite + Music::delay;
    static constexpr double stayWhite = 0.20;
    static constexpr double timeToClear = 1.0;

    bool isOn = false;
    bool changed = false;
    double time = 0.0;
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

// After a photo is taken: the hands lift the camera to the eye, it clicks, and they put it away.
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
        const double before = 0.35;  // seconds in which we just look
        const double after = 0.45;
        time += seconds;
        if (stage == Stage::Raising && renderer.cameraIsUp())
        {
            stage = Stage::Aiming;
            time = 0.0;
        }
        else if (stage == Stage::Aiming && time > before)
        {
            music.playShutter(volume);
            stage = Stage::Clicking;
            time = 0.0;
        }
        else if (stage == Stage::Clicking && time > Music::delay)
        {
            renderer.closeShutter();
            stage = Stage::Looking;
            time = 0.0;
        }
        else if (stage == Stage::Looking && time > after)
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
        Clicking,  // but not heard yet
        Looking,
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
    case Look::Cave:
        return Ground::Stone;
    case Look::Dark:
        return Ground::Soft;
    default:
        return Ground::Sand;
    }
}

// Listens to how we walk, and plays a step whenever a foot comes down. That is where the head is
// lowest, see Walker. As sound is late, each step is started ahead of time.
class Steps
{
public:
    void update(const Motion& motion, double seconds, Look look, Music& music, float volume)
    {
        const double halfTurn = 3.14159265358979;
        double change = motion.stride - lastStride;
        change += change < 0.0 ? 2.0 * halfTurn : 0.0;
        lastStride = motion.stride;
        walked += change;
        const double ahead = seconds > 0.0 ? change / seconds * Music::delay : 0.0;
        const double count = std::floor((walked + ahead) / halfTurn - 0.5);

        // Both feet at once after a jump.
        const bool landed = motion.landing > 0.03f && lastLanding <= 0.03f;
        lastLanding = motion.landing;
        if (landed)
        {
            music.playStep(groundOf(look), 1.6f * volume);
        }
        else if (count > steps)
        {
            music.playStep(groundOf(look), volume);
        }
        steps = std::max(steps, count);
    }

private:
    double lastStride = 0.0;
    double walked = 0.0;  // like the stride, but it never starts again at 0
    double steps = 0.0;
    float lastLanding = 0.0f;
};

static Mood moodOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Mood::Room;
    case Look::Jungle:
        return Mood::Rainy;
    case Look::Cave:
    case Look::Moon:
        return Mood::Deep;
    case Look::Dark:
        return Mood::Gloomy;
    default:
        return Mood::Calm;
    }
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
    Passage passage;
    Lights lights;
    Vanishing vanishing;
    Shoot shoot;
    float buttonLight = 0.0f;
    float cableLight = 0.0f;
    DrawTimer drawTimer;
    Music music;
    const glm::dvec3 entrance(0.0, 0.0, 7.0);
    Camera camera(Geometry::Flat, entrance, 0.0);
    Walker walker;
    Steps footsteps;
    walker.stand(camera, groundIn(picture.look));

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);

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
            app.travel = false;
            passage.start(music, app.settings.musicVolume);
        }
        if (passage.update(input.seconds))
        {
            app.settings.place = placeAfter(app.settings.place);
        }
        renderer.prepare(placeLooks[placeAfter(app.settings.place)]);  // where the violet key leads
        if (app.cinema.hasComeBack())
        {
            camera = leavingCurtain(CinemaVisit::curtainIn(camera.geometry()), camera.geometry(), 1.3);
            walker.stand(camera, groundIn(picture.look));
        }
        const bool unplugged = app.cinema.isUnderWay();
        picture.white = passage.white();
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
            gardener.update(app.settings, gesture.isWaiting() || app.shooting, input.seconds, renderer, picture);
        }
        if (camera.geometry() != geometryOf(picture.space))
        {
            camera.setGeometry(geometryOf(picture.space));
        }
        // Without power it is quiet.
        music.setMood(unplugged ? Mood::Velvet : moodOf(picture.look));
        music.setVolume(app.settings.music ? app.settings.musicVolume * (unplugged ? app.cinema.loudness() : 1.0f) : 0.0f);

        const bool held = app.shooting || app.cinema.holdsUs();
        const glm::dvec2 look = held ? glm::dvec2(0.0) : input.look;
        camera.turn(look.x, look.y);
        app.cinema.turnUs(camera, terminalPlace(picture.look), input.seconds);
        Walker::Input steps = app.screen.isTyping() || held ? Walker::Input() : readWalkKeys(window, app.controls.jump);
        steps.run = false;  // only walking here
        walker.update(camera, steps, groundIn(picture.look), input.seconds);
        if (picture.look == Look::Cave)
        {
            camera.stayWithin(static_cast<double>(caveReach));  // farther in it is too dark
        }
        if (picture.look == Look::Moon)
        {
            for (const MoonStone& stone : moonStones())
            {
                camera.stayOutside(glm::dvec2(stone.middle), static_cast<double>(roomFor(stone)));
            }
            camera.stayWithin(static_cast<double>(moonReach));
        }
        app.controls.jump = false;
        app.cinema.showIn(picture, camera, input.seconds);
        Motion motion = walker.motion();
        footsteps.update(motion, input.seconds, picture.look, music, app.settings.musicVolume);
        motion.lowered = app.nearKeys ? 1.0f : 0.0f;
        renderer.moveHands(motion, glm::vec2(look), static_cast<float>(input.seconds));

        std::optional<glm::vec2> aim;
        app.onButton = app.onCable = false;
        const bool dark = picture.look == Look::Dark;
        app.onSwitch = unplugged ? false : dark ? aimsAtCord(camera, cordPlace()) : picture.look == Look::Lab && aimsAtSwitch(camera);
        if (passage.hasPower() && picture.showTerminals && !app.shooting)
        {
            const Tree terminal = terminalPlace(picture.look);
            aim = unplugged ? std::nullopt : aimAtTerminal(camera, terminal);
            app.onButton = !dark && !unplugged && aimsAtButton(camera, terminal);  // in the dark it has none
            app.onCable = picture.look == Look::Lab && picture.space == Space::Flat && aimsAtCable(camera, terminal);  // the cinema is only in flat space
        }
        app.nearKeys = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f;
        app.aiming = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 1.1f;
        const float quickly = 1.0f - std::exp(-14.0f * static_cast<float>(input.seconds));
        buttonLight += ((app.onButton ? 1.0f : 0.0f) - buttonLight) * quickly;
        cableLight += ((!app.onCable ? 0.0f : unplugged ? 0.2f : 1.0f) - cableLight) * quickly;
        picture.switchGlow += ((app.onSwitch ? 1.0f : 0.0f) - picture.switchGlow) * quickly;

        // The cord is there before the mold glows, so that you know the way out.
        const float cordGlow = dark ? (app.onSwitch ? 1.0f : 0.35f) * picture.terminalGlow : 0.0f;
        picture.cordGlow += (cordGlow - picture.cordGlow) * quickly;
        renderer.setScreen(passage.hasPower() && app.cinema.hasPower() ? app.screen.picture() : 0, buttonLight, cableLight);
        app.screen.draw(design, app.settings, aim, input.seconds, gardener.message(), gardener.failed(), app.onButton);
        if (app.screen.pressed)
        {
            music.playKey(*app.screen.pressed, app.settings.musicVolume);
            app.screen.pressed.reset();
        }

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        width = std::max(width, 1);
        height = std::max(height, 1);
        if (app.shoot && !passage.isUnderWay())
        {
            // The world as we see it now, but without our hands. The camera comes out afterwards.
            RenderSettings photo = picture;
            photo.showHands = false;
            renderer.draw(camera, photo, width, height);
            app.photos.take(gardener.shown(), width, height);
            shoot.start(renderer);
            app.shooting = true;
        }
        app.shoot = false;
        drawTimer.start();
        renderer.draw(camera, picture, width, height);
        drawTimer.stop();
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
