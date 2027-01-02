#include "app.hpp"

#include "shared/menu.hpp"

using namespace engine;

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

App::App(GLFWwindow* window)
{
    controls.showMenu = false;
    controls.steering = true;
    glfwSetWindowUserPointer(window, this);
    glfwSetKeyCallback(window, ::onKey);  // not the member
    glfwSetCharCallback(window, onText);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetScrollCallback(window, onScroll);
}
