#include "game.hpp"

#include "place_sound.hpp"
#include "plants.hpp"

#include "engine/objects/arm.hpp"
#include "engine/objects/lab.hpp"
#include "engine/objects/moon.hpp"
#include "engine/objects/mountain.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace engine;

static const glm::dvec3 entrance(0.0, 0.0, 7.0);  // where we see the whole plant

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

double Game::Frame::aspect() const
{
    return static_cast<double>(width) / static_cast<double>(height);
}

Game::Game(GLFWwindow* ownWindow, Start place)
    : window(ownWindow),
      app(ownWindow),
      comfortFile(app.settings.comfort),
      renderer(makePlantScene(roundPlant(), placeLooks[app.settings.place])),
      design(roundPlant()),
      gardener(roundPlant()),
      panel(ownWindow, design),
      camera(Geometry::Flat, entrance, 0.0),
      frameStart(ownWindow)
{
    picture.look = placeLooks[app.settings.place];
    gardener.plant(design.plant());  // to find out how long F is
    walker.stand(camera, groundIn(picture.look));

    // Drawing the lab for the first time takes a while, so that is done before we start, and not behind its door.
    renderer.draw(camera, picture, 64, 64);

    // Its door and that of the mold can open at any time, and then we look right into them.
    app.physarum = std::make_unique<PhysarumVisit>();
    app.physarum->updateFromOutside(0.0);
    app.physarum->draw(renderer, 64, 64);

    switch (place)
    {
    case Start::Corridor:
        break;
    case Start::PlantsLab:
        app.room = app.settings.room = Room::Plants;
        camera = enteringLab();
        walker.stand(camera, groundIn(picture.look));
        break;
    case Start::Glitch:
        app.room = app.settings.room = Room::Plants;
        app.settings.place = glitchPlace;
        break;
    case Start::MoldLab:
        app.room = app.settings.room = Room::Physarum;
        break;
    case Start::Cinema:
        app.cinema.goInside();  // its curtain leads back to the corridor
        break;
    }
}

void Game::run()
{
    while (!glfwWindowShouldClose(window))
    {
        playFrame();
    }
}

void Game::playFrame()
{
    const FrameStart::Input input = frameStart.update(app.settings, app.controls);
    Frame frame{input.seconds, input.look, 1, 1};
    glfwGetFramebufferSize(window, &frame.width, &frame.height);
    frame.width = std::max(frame.width, 1);
    frame.height = std::max(frame.height, 1);

    if (std::exchange(app.nextTab, false))
    {
        panel.nextTab();
    }
    if (const auto film = app.physarum->takeFilm())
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
        updateCinema(frame);
    }
    app.wheel = 0;
    if (app.cinema.isAway())
    {
        drawCinema(frame);
        return;
    }

    followMenu(frame);
    if (app.room == Room::Plants || (app.room == Room::Corridor && corridor.open(Corridor::Door::Physarum) <= 0.0f))
    {
        app.physarum->switchOff();
    }
    if (app.room == Room::Plants)
    {
        playPlants(frame);
    }
    else
    {
        playIndoors(frame);
    }
}

void Game::finishFrame(const Frame& frame)
{
    if (!app.controls.showMenu)
    {
        Menu::ignoreInput();
    }
    else if (panel.draw(app.settings, app.controls.steering, drawTimer.milliseconds(), gardener.message(), gardener.failed()))
    {
        plantDesign();  // in another room it grows once we are back
    }
    if (app.askToExit)
    {
        overlay.draw("", "Do you want to exit?", "[enter] exit  [esc] stay", frame.width, frame.height);
    }
    glfwSwapBuffers(window);
}

void Game::plantDesign()
{
    gardener.plant(design.plant());
    app.screen.settle();
}

void Game::updateCinema(const Frame& frame)
{
    CinemaVisit::Input visit;
    visit.look = frame.look;
    visit.steps = readWalkKeys(window, false);
    visit.steps.run = false;
    visit.steps.gait = app.settings.comfort.gait();
    visit.leftClick = std::exchange(app.leftSnap, false);
    visit.rightClick = std::exchange(app.rightSnap, false);
    visit.lock = std::exchange(app.lock, false);
    visit.unlock = std::exchange(app.unlock, false);
    visit.askToDelete = std::exchange(app.askToDelete, false);
    visit.yes = std::exchange(app.yes, false);
    visit.no = std::exchange(app.no, false);
    visit.wheel = app.wheel;
    app.photos.update();
    app.cinema.update(visit, frame.seconds, music, app.settings.musicVolume);
}

void Game::drawCinema(const Frame& frame)
{
    music.setMood(Mood::Velvet);
    music.setVolume(app.settings.music ? app.cinema.loudness() * app.settings.musicVolume : 0.0f);
    drawTimer.start();
    app.cinema.draw(frame.width, frame.height);
    drawTimer.stop();
    comfortView.draw(app.settings.comfort, app.cinema.view(), !app.cinema.isSeated(), frame.seconds, frame.width, frame.height);
    finishFrame(frame);
}

void Game::followMenu(const Frame& frame)
{
    if (app.room == Room::Plants && picture.space != Space::Flat)
    {
        app.settings.room = Room::Plants;  // only flat space has a way out
    }
    const bool busy = crossing.isUnderWay() || passage.isUnderWay() || app.cinema.isUnderWay() || app.shooting || app.failing;
    if (!busy && !gesture.isWaiting() && !doorway.isUnderWay() && app.room != app.settings.room)
    {
        doorway.start();
    }
    if (doorway.update(frame.seconds))
    {
        changeRoom();
    }
}

void Game::changeRoom()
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

void Game::playIndoors(const Frame& frame)
{
    playMusicIndoors();
    const PhysarumVisit::Input input = readInputIndoors(frame);
    app.photos.update();
    const std::optional<Room> next = app.room == Room::Physarum ? updateMoldRoom(input, frame) : updateCorridor(input, frame);
    app.onSwitch = app.room == Room::Corridor && corridor.aimsAtSwitch();
    if (next)
    {
        // We are there at once, and the view stays the same.
        app.room = app.settings.room = *next;
        app.onSwitch = false;
        comfortView.changeRoom();
        if (app.room == Room::Plants)
        {
            return;
        }
    }
    if (app.shoot && !app.shooting && !doorway.isUnderWay() && !app.cinema.isUnderWay())
    {
        takePhotoIndoors(frame);
    }
    app.shoot = false;
    drawIndoors(frame);
}

void Game::playMusicIndoors()
{
    const float volume = app.settings.musicVolume;
    const bool unplugged = app.cinema.isUnderWay();  // without power it is quiet
    const std::optional<Look> station = app.room == Room::Physarum ? app.physarum->station() : std::nullopt;
    music.setMood(unplugged ? Mood::Velvet : station ? moodOf(*station) : Mood::Room);
    music.setVolume(app.settings.music ? volume * (unplugged ? app.cinema.loudness() : station ? musicShareOf(*station) : 1.0f) : 0.0f);
}

PhysarumVisit::Input Game::readInputIndoors(const Frame& frame)
{
    const float volume = app.settings.musicVolume;
    if (const Magic magic = gesture.update(frame.seconds, app.leftSnap, app.rightSnap, renderer, music, volume); magic != Magic::None)
    {
        snap = magic;
    }
    const bool heard = !gesture.isWaiting();
    app.shooting = shoot.update(frame.seconds, renderer, music, volume);

    PhysarumVisit::Input input;
    if (!app.shooting)
    {
        input.look = frame.look;
        input.steps = readWalkKeys(window, app.controls.jump);
        input.steps.run = false;
        input.steps.gait = app.settings.comfort.gait();
    }
    input.leftSnap = heard && snap == Magic::Grow;
    input.rightSnap = heard && snap == Magic::Vary;
    input.lock = std::exchange(app.lock, false);
    input.unlock = std::exchange(app.unlock, false);
    input.tune = std::exchange(app.tune, 0);
    input.held = app.shooting;
    snap = heard ? Magic::None : snap;
    app.leftSnap = app.rightSnap = app.controls.jump = false;
    return input;
}

std::optional<Room> Game::updateMoldRoom(const PhysarumVisit::Input& input, const Frame& frame)
{
    app.physarum->update(input, frame.aspect(), frame.seconds, renderer, music, app.settings.musicVolume);
    if (!app.physarum->wantsToLeave() || doorway.isUnderWay())
    {
        return {};
    }
    app.physarum->stopFilm();
    app.physarum->switchRadioOff();
    corridor.enter(Corridor::Door::Physarum, app.physarum->leave(Corridor::doorPlace(Corridor::Door::Physarum)));
    return Room::Corridor;
}

std::optional<Room> Game::updateCorridor(const PhysarumVisit::Input& input, const Frame& frame)
{
    prepareLab(frame);
    corridor.setReady(Corridor::Door::LSystems, plantsReady);
    corridor.setReady(Corridor::Door::Physarum, true);
    corridor.update(input.look, input.steps, frame.seconds, app.cinema, renderer, music, app.settings.musicVolume);
    if (corridor.open(Corridor::Door::Physarum) > 0.0f)
    {
        app.physarum->updateFromOutside(frame.seconds);
    }

    const std::optional<Corridor::Door> goal = corridor.goal();
    if (!goal || doorway.isUnderWay())
    {
        return {};
    }
    if (*goal == Corridor::Door::Physarum)
    {
        app.physarum->enter(corridor.leave(*goal, PhysarumLab::doorPlace()));
        return Room::Physarum;
    }
    const Visitor visitor = corridor.leave(*goal, labDoorPlace());
    camera = visitor.camera;
    walker = visitor.walker;
    footsteps = visitor.footsteps;
    labDoor = visitor.door;
    return Room::Plants;
}

void Game::prepareLab(const Frame& frame)
{
    if (corridor.isNear(Corridor::Door::LSystems) && !doorway.isUnderWay())
    {
        // That door only leads to the lab, wherever the plant was before. It waits for the plant.
        app.settings.place = labPlace;
        app.settings.growth = Growth::Tree;
        app.settings.space = Space::Flat;
        app.screen.paper = false;
        app.screen.draw(design, app.settings, std::nullopt, frame.seconds, gardener.message(), gardener.failed());
        terminals.screen = app.screen.picture();
        renderer.setTerminals(terminals);
    }
    const bool wasReady = plantsReady;
    if (app.settings.place == labPlace && app.settings.growth == Growth::Tree && app.settings.space == Space::Flat)
    {
        gardener.update(app.settings, !renderer.nextTreesAreReady(), frame.seconds, renderer, picture);
    }
    plantsReady = picture.look == Look::Lab && picture.space == Space::Flat;
    if (plantsReady && (!wasReady || renderer.isPreparingTrees()))
    {
        // Nobody sees this, but every time it makes a little more of the next plant ready.
        RenderSettings unseen = picture;
        unseen.showHands = false;
        renderer.draw(enteringLab(), unseen, 64, 64);
    }
}

void Game::takePhotoIndoors(const Frame& frame)
{
    // As in takePhotoOfPlant(), and the mold alone if we look at it.
    if (app.room == Room::Physarum && app.physarum->aimsAtMold())
    {
        app.photos.take(app.physarum->notes(), app.physarum->photoOfMold());
    }
    else if (app.room == Room::Physarum)
    {
        app.photos.take({std::nullopt, {{"Biome", "Slime mold lab"}}}, takePhoto([&](int wide, int high) { drawMoldRoom(wide, high, false); }, frame.width, frame.height));
    }
    else
    {
        app.photos.take({std::nullopt, {{"Biome", "Corridor"}}}, takePhoto([&](int wide, int high) { drawCorridor(wide, high, false); }, frame.width, frame.height));
    }
    shoot.start(renderer);
    app.shooting = true;
}

void Game::drawIndoors(const Frame& frame)
{
    const bool inMoldRoom = app.room == Room::Physarum;
    drawTimer.start();
    if (inMoldRoom)
    {
        drawMoldRoom(frame.width, frame.height, true);
    }
    else
    {
        drawCorridor(frame.width, frame.height, true);
    }
    const bool watching = inMoldRoom && (app.physarum->aims() || app.physarum->watches());
    comfortView.draw(app.settings.comfort, inMoldRoom ? app.physarum->view() : corridor.view(), !watching && !app.shooting, frame.seconds, frame.width, frame.height);
    renderer.darken(std::max(doorway.black(), inMoldRoom ? 0.0f : corridor.black()), frame.width, frame.height);
    drawTimer.stop();
    finishFrame(frame);
}

void Game::playPlants(const Frame& frame)
{
    growPlant(frame);
    travel(frame);
    if (std::exchange(app.flip, false) && !passage.isUnderWay() && !gesture.isWaiting())
    {
        lights.pull(picture.look == Look::Dark, renderer, music, app.settings.musicVolume);
    }
    if (lights.update(frame.seconds, app.settings, picture, terminals, music, app.settings.musicVolume))
    {
        // Back to where we see the whole plant.
        camera = Camera(camera.geometry(), entrance, 0.0);
        walker.stand(camera, groundIn(Look::Dark));
    }
    vanishing.update(frame.seconds, app.settings.showTerminal, music, app.settings.musicVolume, picture.showTerminals);
    gardener.update(app.settings, gesture.isWaiting() || app.shooting || crossing.holdsPlant() || lights.isFailing(), frame.seconds, renderer, picture);
    crossing.update(frame.seconds, gardener.failed(), renderer, music, app.settings.musicVolume, picture);
    if (camera.geometry() != geometryOf(picture.space))
    {
        camera.setGeometry(geometryOf(picture.space));
    }
    music.setMood(moodOf(picture.look));
    music.setVolume(app.settings.music ? app.settings.musicVolume * musicShareOf(picture.look) : 0.0f);

    const bool held = app.shooting || lights.holdsUs() || passage.isUnderWay();
    useScreenLock(held);
    if (!walk(frame, held))
    {
        return;
    }
    aim(frame);

    if (std::exchange(app.shoot, false) && !passage.isUnderWay())
    {
        takePhotoOfPlant(frame);
    }
    drawTimer.start();
    drawPlants(picture, frame.width, frame.height);
    drawTimer.stop();

    // The computer's screen has a pointer in the same place.
    const bool showDot = !app.aiming && !app.shooting && !passage.isUnderWay();
    comfortView.draw(app.settings.comfort, camera, showDot, frame.seconds, frame.width, frame.height);
    finishFrame(frame);
}

void Game::growPlant(const Frame& frame)
{
    const Magic magic = gesture.update(frame.seconds, app.leftSnap, app.rightSnap, renderer, music, app.settings.musicVolume);
    app.leftSnap = app.rightSnap = false;
    if (magic == Magic::Grow && app.screen.again && !app.screen.changed && !app.screen.surprise)
    {
        // Exactly the plant on the photo.
        if (app.settings.growth == Growth::Tree)
        {
            app.settings.space = app.screen.again->space;
        }
        plantDesign();
    }
    else if (apply(magic, design, app.screen, app.settings))
    {
        plantDesign();
        if (magic == Magic::ChangeSpace && app.settings.space != picture.space)
        {
            crossing.start(app.settings.space, gesture.timeLeft());
            gesture.beSilent();
        }
    }
}

void Game::travel(const Frame& frame)
{
    app.photos.update();
    app.shooting = shoot.update(frame.seconds, renderer, music, app.settings.musicVolume);
    if (app.travel && placeLooks[*app.travel] != picture.look && !gesture.isWaiting())
    {
        const Look goal = placeLooks[*app.travel];
        passage.start(*app.travel, camera, picture, music, app.settings.musicVolume);
        renderer.prepare(goal, plantPlaces(goal), picture.space);
        walker.stand(camera, groundIn(picture.look));
    }
    app.travel.reset();
    if (const std::optional<int> place = passage.update(frame.seconds, music))
    {
        app.settings.place = *place;
    }
}

// F takes us to the screen, and Esc back. If the computer is gone, or in another place, we stand before it again.
void Game::useScreenLock(bool held)
{
    const Tree computer = terminalPlace(picture.look);
    const bool canLock = picture.showTerminals && !passage.isUnderWay() && !crossing.isUnderWay() && !lights.isFailing();
    if (!app.screenLock.isFree() && (!canLock || !app.screenLock.fits(camera, computer)))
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
    else if (app.lock && canLock && !held && (looksAtTerminal(camera, computer) || !app.screenLock.isFree()))
    {
        app.screenLock.enter(camera, computer);
    }
    app.lock = app.unlock = false;
}

bool Game::walk(const Frame& frame, bool held)
{
    const double slowly = frame.seconds * lights.pace();
    const bool locked = !app.screenLock.isFree();
    app.screenLock.update(camera, held ? glm::dvec2(0.0) : frame.look, frame.aspect(), frame.seconds);

    const glm::dvec2 look = held || locked ? glm::dvec2(0.0) : frame.look;
    camera.turn(look.x, look.y);
    lights.turnUs(camera, terminalPlace(picture.look), frame.seconds);
    Walker::Input steps = app.screen.isTyping() || held || locked ? Walker::Input() : readWalkKeys(window, app.controls.jump);
    steps.run = false;  // only walking here
    steps.gait = app.settings.comfort.gait();
    if (!passage.isUnderWay() && !locked)
    {
        walker.update(camera, steps, groundIn(picture.look), slowly);
    }
    if (picture.look == Look::Lab && !held && !locked && !useLabDoor(frame))
    {
        return false;
    }
    stayOutsideOfThings();
    app.controls.jump = false;

    picture.black = doorway.black();
    picture.doorOpen = labDoor.open();
    passage.show(camera, frame.aspect(), picture, terminals, app.screen, music, app.settings.musicVolume);
    if (app.travelling && !passage.isUnderWay())
    {
        walker.stand(camera, groundIn(picture.look));  // the ground is not as high as where we came from
    }
    app.travelling = passage.isUnderWay();

    Motion motion = locked ? Motion() : walker.motion();
    footsteps.update(motion, slowly, groundOf(picture.look), music, app.settings.musicVolume);
    picture.showHands = app.screenLock.share() < 0.5f || app.shooting;
    motion.lowered = app.nearKeys || passage.isUnderWay() ? 1.0f : 0.0f;
    renderer.moveHands(motion, glm::vec2(look), static_cast<float>(slowly));
    return true;
}

bool Game::useLabDoor(const Frame& frame)
{
    const bool usable = picture.space == Space::Flat && !lights.isFailing() && !crossing.isUnderWay();
    labDoor.update(usable && isNearLabDoor(camera), frame.seconds);
    stayInLab(camera, usable ? labDoor.open() : 0.0f);
    if (isThroughLabDoor(camera) && !doorway.isUnderWay())
    {
        corridor.enter(Corridor::Door::LSystems, {throughDoor(camera, labDoorPlace(), Corridor::doorPlace(Corridor::Door::LSystems)), walker, footsteps, labDoor});
        camera = enteringLab();  // for when the menu leads back here
        walker.stand(camera, groundIn(Look::Lab));
        labDoor = AutoDoor();
        app.room = app.settings.room = Room::Corridor;
        comfortView.changeRoom();
        return false;
    }
    if (picture.showTerminals)
    {
        const glm::vec3 computer = terminalPlace(picture.look).position;
        camera.stayOutside({computer.x, computer.z}, 0.75);
    }
    return true;
}

void Game::stayOutsideOfThings()
{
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
}

// Whether a place on the screen of a computer, from 0 to 1, is no farther beyond its edges than this.
static bool isAround(const std::optional<glm::vec2>& place, float beside, float below)
{
    return place && place->x > -beside && place->x < 1.0f + beside && place->y > -beside && place->y < 1.0f + below;
}

void Game::aim(const Frame& frame)
{
    std::optional<glm::vec2> pointer;
    int key = -1;  // as in App::onKey
    const bool locked = !app.screenLock.isFree();
    const bool dark = picture.look == Look::Dark;
    app.onSwitch = dark && !locked && aimsAtCord(camera, cordPlace());
    if (locked)
    {
        pointer = app.screenLock.pointer();
    }
    else if (!passage.isUnderWay() && picture.showTerminals && !app.shooting && !lights.isFailing())
    {
        const Tree terminal = terminalPlace(picture.look);
        pointer = aimAtTerminal(camera, terminal);
        key = dark ? -1 : aimsAtKey(camera, terminal).value_or(-1);  // in the dark it has none
        app.onSwitch = app.onSwitch || (picture.look == Look::Lab && aimsAtCable(camera, terminal));
        const bool thereAlready = key >= 0 && placeLooks[key] == picture.look && key != labPlace;  // the key of the lab leads on from there
        if (isAround(pointer, 0.0f, 0.0f) || thereAlready)
        {
            key = -1;  // the screen comes first
        }
    }
    app.onKey = key >= 0 ? std::optional(key) : std::nullopt;
    app.nearKeys = locked || isAround(pointer, 0.1f, 1.2f);
    app.aiming = locked || (isAround(pointer, 0.1f, 0.1f) && key < 0);

    // What we look at lights up.
    const float quickly = 1.0f - std::exp(-14.0f * static_cast<float>(frame.seconds));
    for (std::size_t i = 0; i < terminals.keys.size(); ++i)
    {
        terminals.keys[i] += ((key == static_cast<int>(i) ? 1.0f : 0.0f) - terminals.keys[i]) * quickly;
    }
    terminals.cable += ((app.onSwitch && !dark && !lights.isFailing() ? 1.0f : 0.0f) - terminals.cable) * quickly;

    // The cord is there before the mold glows, so that you know the way out.
    const float cordGlow = dark ? (app.onSwitch ? 1.0f : 0.35f) * picture.terminalGlow : 0.0f;
    picture.cordGlow += (cordGlow - picture.cordGlow) * quickly;
    drawScreen(frame, pointer);
}

void Game::drawScreen(const Frame& frame, const std::optional<glm::vec2>& pointer)
{
    app.screen.paper = picture.look == Look::Mountain || picture.look == Look::Pretty;
    app.screen.draw(design, app.settings, pointer, frame.seconds * lights.pace(), gardener.message(), gardener.failed(), app.screenLock.isInside());
    terminals.screen = app.screen.picture();
    renderer.setTerminals(terminals);
    if (app.screen.pressed)
    {
        music.playKey(*app.screen.pressed, app.settings.musicVolume);
        app.screen.pressed.reset();
    }
}

void Game::takePhotoOfPlant(const Frame& frame)
{
    // The world as we see it now, but without our hands. The camera comes out afterwards.
    RenderSettings photo = picture;
    photo.showHands = false;
    photo.warping = false;  // that needs pictures of the window
    app.photos.take({gardener.shown(), {}}, takePhoto([&](int wide, int high) { drawPlants(photo, wide, high); }, frame.width, frame.height));
    shoot.start(renderer);
    app.shooting = true;
}

void Game::drawCorridor(int width, int height, bool hands)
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
}

void Game::drawMoldRoom(int width, int height, bool hands)
{
    corridor.drawFrom(Corridor::Door::Physarum, app.physarum->view(), PhysarumLab::doorPlace(), app.physarum->doorOpen(), width, height);
    app.physarum->draw(renderer, width, height, hands);
}

void Game::drawPlants(RenderSettings settings, int width, int height)
{
    settings.overCorridor = settings.look == Look::Lab && settings.space == Space::Flat && settings.bend == 0.0f && settings.doorOpen > 0.0f;
    if (settings.overCorridor)
    {
        corridor.drawFrom(Corridor::Door::LSystems, camera, labDoorPlace(), settings.doorOpen, width, height);
    }
    renderer.draw(camera, settings, width, height);
}
