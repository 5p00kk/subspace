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

#include "game.hpp"

#include <cstdio>
#include <string_view>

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
        Game(window, place).run();
    });
}
