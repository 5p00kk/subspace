#pragma once

#include "cinema_visit.hpp"
#include "photos.hpp"
#include "physarum_visit.hpp"
#include "screen.hpp"
#include "screen_lock.hpp"
#include "settings.hpp"
#include "shared/program.hpp"

#include <memory>
#include <optional>

// What the keys and the mouse have asked for, and what they can reach.
struct App
{
    explicit App(GLFWwindow* window);  // listens to the window from now on
    App(const App&) = delete;
    App& operator=(const App&) = delete;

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
