#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/screenshot.hpp"
#include "engine/core/video_player.hpp"
#include "engine/core/walker.hpp"
#include "engine/music/music.hpp"
#include "engine/objects/curtain.hpp"
#include "engine/rendering/cinema.hpp"
#include "caption.hpp"
#include "photos.hpp"
#include "steps.hpp"

#include <future>
#include <memory>
#include <optional>
#include <string>

// Throws one photo after the other onto a screen, in all of their colours. Videos run over and over. The light goes out
// while it changes them.
class Projector
{
public:
    Projector() = default;
    ~Projector();
    Projector(const Projector&) = delete;
    Projector& operator=(const Projector&) = delete;

    // Call once per frame. An empty path is for no photo at all. It gets everything ready even while
    // it is not "on".
    void update(const std::string& path, bool on, double seconds);

    // Lets go of what is shown, as nobody watches.
    void stop();

    GLuint picture() const;  // 0 if there is none
    float shape() const;
    float brightness() const;

private:
    void upload(const engine::Picture& photo);

    std::future<engine::Picture> loading;
    std::string loadingPath;
    std::unique_ptr<engine::VideoPlayer> nextVideo;
    std::string nextVideoPath;
    std::unique_ptr<engine::VideoPlayer> video;  // if that is shown
    std::string shown;
    bool somethingShown = false;  // even if that is the empty screen
    GLuint texture = 0;
    bool usable = false;
    int textureWidth = 0;
    int textureHeight = 0;
    float pictureShape = 1.0f;
    float light = 0.0f;
};

// Behind the light switch of the corridor: a cinema that shows our photos. When the switch is pressed, the
// lamps fail, and a curtain hangs at the far end. Behind it is nothing but the dark,
// until a lamp goes on above a seat. Once we sit there the screen comes on, and we control it. The
// gap in the curtain at the back leads out again, and then the power comes back.
class CinemaVisit
{
public:
    explicit CinemaVisit(Photos& photos);

    // Turns everything off, or on again as long as we have not gone through the curtain.
    void flipSwitch(engine::Music& music, float volume);

    // We are in it right away, and sit in front of the newest photo. The view is free.
    void goInside();

    // From then until the power is back.
    bool isUnderWay() const;

    // Whether we see the cinema, and not the corridor.
    bool isAway() const;

    // How we see it then, and whether we sit, or are about to.
    const engine::Camera& view() const;
    bool isSeated() const;

    // Whether the lamps are on.
    bool hasPower() const;

    // True once after we went back through the curtain. We should stand before it then.
    bool hasComeBack();

    // While we slip through the curtain we cannot turn or walk.
    bool holdsUs() const;

    // What becomes of the corridor.
    struct Shown
    {
        float outage = 0.0f;  // from 0 to 1, how much of all light is gone
        float black = 0.0f;   // the same, but really all of it
        std::optional<engine::Curtain> curtain;
    };

    // Call once per frame while we are in the corridor. "curtain" is where it would hang. Notices when we go through it.
    Shown show(engine::Curtain curtain, const engine::Camera& camera, double seconds);

    // Of the cinema's music, from 0 to 1.
    float loudness() const;

    struct Input
    {
        glm::dvec2 look{0.0};
        engine::Walker::Input steps;
        bool leftClick = false;
        bool rightClick = false;
        bool lock = false;    // rest our view on the screen, or
        bool unlock = false;  // free it again
        bool askToDelete = false;  // what we see, which only works while the view is locked
        bool yes = false;          // the answers to that
        bool no = false;
        int wheel = 0;  // how many clicks it was turned, or how often an arrow was pressed
    };
    void update(const Input& input, double seconds, engine::Music& music, float volume);

    // Whether our view rests on the screen. Letters do not make us walk then.
    bool isLocked() const;
    bool isAsking() const;  // whether it shall really be deleted
    void draw(int width, int height);

private:
    enum class Stage
    {
        Outside,
        Pressing,  // but not heard yet
        Dark,     // we are still in the corridor
        Entering,
        Void,     // all black: we walk, but get nowhere, until the cinema is ready
        Inside,
        Leaving,
        PowerOn   // in the corridor again, or still
    };
    enum class Body
    {
        Walking,
        SittingDown,
        Sitting
    };
    void showNewest();
    void enterVoid();
    void getReady();
    void walk(const Input& input, double seconds, engine::Music& music, float volume);
    void sit(const Input& input, double seconds, engine::Music& music, float volume);
    void holdView(const glm::dvec2& look, double seconds);
    void change(int step, engine::Music& music, float volume);
    void deleteShown(engine::Music& music, float volume);

    Photos& photos;
    Projector projector;
    std::unique_ptr<Caption> caption;        // these two are made once we go there
    std::unique_ptr<engine::Cinema> cinema;
    engine::Camera camera;
    engine::Walker walker;
    Stage stage = Stage::Outside;
    Body body = Body::Walking;
    double time = 0.0;  // seconds since the stage began
    double sitting = 0.0;
    std::unique_ptr<Overlay> overlay;
    bool asking = false;    // see isAsking()
    bool locked = false;    // our view rests on the photo, whatever the mouse does
    float straight = 0.0f;  // from 0 to 1, how much the view is straightened, which it is while it is locked
    std::size_t index = 0;
    float seatGlow = 0.0f;
    float curtainOpen = 0.0f;  // half of the gap's width, in units
    int ready = 0;             // how many of the steps are done that make the cinema
    bool screenOn = false;     // from when we sit down for the first time
    float spot = 0.0f;         // from 0 to 1, the lamp above the seat
    Steps footsteps;
    bool seated = false;  // whether we were heard to
    bool switched = false;  // whether the lamps of the corridor were switched on again as we leave
    bool cameBack = false;
    bool touched = false;  // whether the curtain was heard on the way in
};
