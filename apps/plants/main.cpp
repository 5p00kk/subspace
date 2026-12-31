// Walk around a plant that grows from rules.
//
//     ./run-nvidia.sh plants [flat]
//
// The terminal beside the plant shows its rules. Look at its screen to change them with the
// mouse and the keyboard, and click anywhere else to grow the result, or with the right button
// for another one like it. G and T do the same. C makes the terminal vanish. Tab opens a menu
// with everything there is, for debugging.
//
// A violet key on the terminal leads to the next place. The switch beside the lab's door turns
// the light off, and a cord in the dark turns it on again.

#include "engine/engine.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/terminal.hpp"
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
    ChangeSpace,
    ChangeGrowth  // tree or mold
};

// What the callbacks can reach.
struct App
{
    Settings settings;
    Controls controls;
    Screen screen;
    bool aiming = false;         // we look at the terminal's screen
    bool nearKeys = false;       // or anywhere at the terminal
    bool onButton = false;       // or at its violet button
    bool onSwitch = false;       // or at the light switch in the lab, or the cord in the dark
    bool flip = false;           // which was pressed since the last frame
    bool travel = false;         // we want to go to the next place
    Magic magic = Magic::None;  // its key went down since the last frame
};

static void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int mods)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    const bool typing = app.screen.isTyping();
    if (typing || action == GLFW_RELEASE)
    {
        app.screen.onKey(key, action != GLFW_RELEASE, mods);
    }
    if (typing || action != GLFW_PRESS || Menu::wantsKeyboard())
    {
        return;
    }
    Settings& settings = app.settings;
    switch (key)
    {
    case GLFW_KEY_G:
        app.magic = Magic::Grow;
        break;
    case GLFW_KEY_T:
        app.magic = Magic::Vary;
        break;
    case GLFW_KEY_H:
        app.magic = Magic::ChangeSpace;
        break;
    case GLFW_KEY_N:
        app.magic = Magic::ChangeGrowth;
        break;
    case GLFW_KEY_C:
        settings.showTerminal = !settings.showTerminal;
        break;
    case GLFW_KEY_P:
        if (settings.growth == Growth::Tree)
        {
            app.travel = true;
        }
        break;
    case GLFW_KEY_ESCAPE:
        // The menu is only for debugging here, so do not show it first.
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        break;
    default:
        app.controls.onKey(window, key, settings);
        break;
    }
}

static void onText(GLFWwindow* window, unsigned int character)
{
    App& app = *static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app.screen.isTyping())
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
    if (down && app.controls.steering)
    {
        if (left && app.aiming)
        {
            app.screen.onMouseButton(true);
        }
        else if (left && app.onButton)
        {
            app.travel = true;
        }
        else if (left && app.onSwitch)
        {
            app.flip = true;
        }
        else if (!app.nearKeys && !app.onSwitch && !app.onButton && (left || button == GLFW_MOUSE_BUTTON_RIGHT))
        {
            // Not at anything, so it is for the plant.
            app.magic = left ? Magic::Grow : Magic::Vary;
        }
    }
    app.controls.onMouseButton(action);
}

// Snaps the fingers, and says when that is heard and when it takes effect. The right hand varies
// the plant, like the right mouse button, and the left one does everything else.
class Gesture
{
public:
    void start(Magic magic, Renderer& renderer)
    {
        if (left > 0.0)
        {
            return;
        }
        varying = magic == Magic::Vary;
        silent = true;
        renderer.snapFingers(!varying);
        left = static_cast<double>(Hands::timeToClick);
    }

    void update(double seconds, Music& music, float volume)
    {
        left -= seconds;
        if (silent && left < Music::delay)
        {
            varying ? music.playDeepSnap(volume) : music.playSnap(volume);
            silent = false;
        }
    }

    bool isWaiting() const
    {
        return left > 0.0;
    }

private:
    double left = 0.0;  // seconds until it takes effect
    bool silent = false;
    bool varying = false;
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
            music.playRocks(volume);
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
    const bool tree = settings.growth == Growth::Tree;
    if (magic == Magic::Grow)
    {
        design.followRules();
    }
    else if (magic == Magic::Vary)
    {
        design.varyAgain();
    }
    else if (magic == Magic::ChangeSpace && tree)
    {
        settings.space = settings.space == Space::Flat ? Space::Hyperbolic : Space::Flat;
    }
    else if (magic == Magic::ChangeGrowth)
    {
        settings.growth = tree ? Growth::Mold : Growth::Tree;
    }
    return true;
}

static Mood moodOf(Look look)
{
    switch (look)
    {
    case Look::Lab:
        return Mood::Synthetic;
    case Look::Jungle:
        return Mood::Rainy;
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
    float buttonLight = 0.0f;
    DrawTimer drawTimer;
    Music music;
    const glm::dvec3 entrance(0.0, 0.0, 7.0);
    Camera camera(Geometry::Flat, entrance, 0.0);
    Walker walker;
    walker.stand(camera, groundIn(picture.look));

    FrameStart frameStart(window);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        const FrameStart::Input input = frameStart.update(app.settings, app.controls);

        if (app.magic != Magic::None)
        {
            gesture.start(app.magic, renderer);
            if (apply(app.magic, design, app.screen, app.settings))
            {
                gardener.plant(design.plant());
                app.screen.changed = false;
            }
            app.magic = Magic::None;
        }
        if (app.travel)
        {
            app.travel = false;
            passage.start(music, app.settings.musicVolume);
        }
        if (passage.update(input.seconds))
        {
            app.settings.place = (app.settings.place + 1) % placeCount;
        }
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
        gesture.update(input.seconds, music, app.settings.musicVolume);
        vanishing.update(input.seconds, app.settings.showTerminal, music, app.settings.musicVolume, picture.showTerminals);
        gardener.update(app.settings, gesture.isWaiting(), input.seconds, renderer, picture);
        if (camera.geometry() != geometryOf(picture.space))
        {
            camera.setGeometry(geometryOf(picture.space));
        }
        music.setMood(moodOf(picture.look));
        music.setVolume(app.settings.music ? app.settings.musicVolume : 0.0f);

        camera.turn(input.look.x, input.look.y);
        const Walker::Input steps = app.screen.isTyping() ? Walker::Input() : readWalkKeys(window, app.controls.jump);
        walker.update(camera, steps, groundIn(picture.look), input.seconds);
        app.controls.jump = false;
        Motion motion = walker.motion();
        motion.lowered = app.nearKeys ? 1.0f : 0.0f;
        renderer.moveHands(motion, glm::vec2(input.look), static_cast<float>(input.seconds));

        std::optional<glm::vec2> aim;
        app.onButton = false;
        const bool dark = picture.look == Look::Dark;
        app.onSwitch = dark ? aimsAtCord(camera, cordPlace()) : picture.look == Look::Lab && aimsAtSwitch(camera);
        if (passage.hasPower() && picture.showTerminals)
        {
            const Tree terminal = terminalPlace(picture.look);
            aim = aimAtTerminal(camera, terminal);
            app.onButton = !dark && aimsAtButton(camera, terminal);  // in the dark it has none
        }
        app.nearKeys = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 2.2f;
        app.aiming = aim && aim->x > -0.1f && aim->x < 1.1f && aim->y > -0.1f && aim->y < 1.1f;
        const float quickly = 1.0f - std::exp(-14.0f * static_cast<float>(input.seconds));
        buttonLight += ((app.onButton ? 1.0f : 0.0f) - buttonLight) * quickly;
        picture.switchGlow += ((app.onSwitch ? 1.0f : 0.0f) - picture.switchGlow) * quickly;

        // The cord is there before the mold glows, so that you know the way out.
        const float cordGlow = dark ? (app.onSwitch ? 1.0f : 0.35f) * picture.terminalGlow : 0.0f;
        picture.cordGlow += (cordGlow - picture.cordGlow) * quickly;
        renderer.setScreen(passage.hasPower() ? app.screen.picture() : 0, buttonLight);
        app.screen.draw(design, app.settings, aim, input.seconds, gardener.message(), gardener.failed(), app.onButton);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        drawTimer.start();
        renderer.draw(camera, picture, std::max(width, 1), std::max(height, 1));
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
