#pragma once

#include "app.hpp"
#include "caption.hpp"
#include "corridor_visit.hpp"
#include "crossing.hpp"
#include "design.hpp"
#include "doorway.hpp"
#include "gardener.hpp"
#include "gesture.hpp"
#include "lights.hpp"
#include "panel.hpp"
#include "passage.hpp"
#include "shoot.hpp"
#include "steps.hpp"
#include "vanishing.hpp"
#include "shared/comfort.hpp"
#include "shared/draw_timer.hpp"
#include "shared/program.hpp"

#include "engine/engine.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/glm.hpp>

#include <optional>

// Where the program starts.
enum class Start
{
    Corridor,
    PlantsLab,
    MoldLab,
    Cinema,
    Glitch
};

// All rooms, and the ways between them. In each frame one of them moves on and is drawn: the cinema, the corridor, the lab of the mold,
// or wherever the plant stands.
class Game
{
public:
    Game(GLFWwindow* window, Start place);
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void run();  // until the window is closed

private:
    // What is the same for everything in one frame.
    struct Frame
    {
        double seconds;
        glm::dvec2 look;  // how far the mouse turned us
        int width;
        int height;

        double aspect() const;
    };
    void playFrame();

    // Over the finished picture of any room: the menu and the question whether to exit. Then it is shown.
    void finishFrame(const Frame& frame);

    void updateCinema(const Frame& frame);
    void drawCinema(const Frame& frame);

    // To another room through the menu, when it is dark for a moment.
    void followMenu(const Frame& frame);
    void changeRoom();

    // The corridor and the lab of the mold.
    void playIndoors(const Frame& frame);
    void playMusicIndoors();
    PhysarumVisit::Input readInputIndoors(const Frame& frame);
    std::optional<Room> updateMoldRoom(const PhysarumVisit::Input& input, const Frame& frame);  // these two return where we went on foot
    std::optional<Room> updateCorridor(const PhysarumVisit::Input& input, const Frame& frame);
    void prepareLab(const Frame& frame);  // for when its door opens
    void takePhotoIndoors(const Frame& frame);
    void drawIndoors(const Frame& frame);

    // The plant, in the lab or anywhere else.
    void playPlants(const Frame& frame);
    void growPlant(const Frame& frame);
    void travel(const Frame& frame);
    void useScreenLock(bool held);
    bool walk(const Frame& frame, bool held);  // false if that led out of the lab
    bool useLabDoor(const Frame& frame);       // the same
    void stayOutsideOfThings();
    void aim(const Frame& frame);  // finds out what we look at
    void drawScreen(const Frame& frame, const std::optional<glm::vec2>& pointer);
    void takePhotoOfPlant(const Frame& frame);
    void plantDesign();

    // The rooms as we see them, with what is behind an open door.
    void drawCorridor(int width, int height, bool hands);
    void drawMoldRoom(int width, int height, bool hands);
    void drawPlants(engine::RenderSettings settings, int width, int height);

    GLFWwindow* window;
    App app;
    ComfortFile comfortFile;
    engine::RenderSettings picture;
    engine::Renderer renderer;
    Design design;
    Gardener gardener;
    Panel panel;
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
    engine::TerminalState terminals;
    DrawTimer drawTimer;
    ComfortView comfortView;
    engine::Music music;
    engine::Camera camera;
    engine::Walker walker;
    Steps footsteps;
    Overlay overlay;
    FrameStart frameStart;
    bool plantsReady = true;  // the lab can be seen through its door
};
