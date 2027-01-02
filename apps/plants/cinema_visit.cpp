#include "cinema_visit.hpp"

#include "engine/core/geometry.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <utility>

using namespace engine;

// Seconds.
static const double timeToFail = 0.9;    // the lamps flicker
static const double timeToHang = 1.4;    // until the curtain can be entered, once it is dark
static const double timeToEnter = 0.45;
static const double timeToLeave = 0.3;
static const double timeToWake = 0.45;   // the lamps blink, and then stay on

Projector::~Projector()
{
    glDeleteTextures(1, &texture);
}

void Projector::update(const std::string& path, bool on, double seconds)
{
    const bool right = somethingShown && shown == path;
    light = std::clamp(light + static_cast<float>(seconds) * (right && on ? 1.3f : -5.0f), 0.0f, 1.0f);
    if (right)
    {
        if (const std::optional<Picture> next = video && on ? video->update(seconds) : std::nullopt)
        {
            upload(*next);
        }
        return;
    }
    if (path.empty())
    {
        if (light <= 0.0f)
        {
            video.reset();
            usable = false;
            shown = path;
            somethingShown = true;
        }
        return;
    }
    if (isVideo(path))
    {
        if (!nextVideo || nextVideoPath != path)
        {
            nextVideo = std::make_unique<VideoPlayer>(path);
            nextVideoPath = path;
        }
        if (light > 0.0f)
        {
            return;
        }
        const std::optional<Picture> first = nextVideo->update(seconds);
        if (!first && !nextVideo->failed())
        {
            return;
        }
        usable = first.has_value();
        if (first)
        {
            upload(*first);
        }
        video = std::move(nextVideo);
        shown = path;
        somethingShown = true;
        return;
    }
    nextVideo.reset();
    if (!loading.valid())
    {
        loadingPath = path;
        loading = std::async(std::launch::async, loadPicture, path);
    }
    if (light > 0.0f || loading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    {
        return;
    }
    try
    {
        const Picture photo = loading.get();
        if (loadingPath != path)
        {
            return;  // we want another one by now
        }
        video.reset();
        upload(photo);
        usable = true;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "error: %s\n", error.what());
        usable = false;
    }
    shown = loadingPath;
    somethingShown = true;
}

void Projector::stop()
{
    video.reset();
    nextVideo.reset();
    somethingShown = false;
}

void Projector::upload(const Picture& photo)
{
    if (texture == 0)
    {
        glGenTextures(1, &texture);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (photo.width == textureWidth && photo.height == textureHeight)
    {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, photo.width, photo.height, GL_RGB, GL_UNSIGNED_BYTE, photo.pixels.data());
    }
    else
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8, photo.width, photo.height, 0, GL_RGB, GL_UNSIGNED_BYTE, photo.pixels.data());
        textureWidth = photo.width;
        textureHeight = photo.height;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    pictureShape = static_cast<float>(photo.width) / static_cast<float>(photo.height);
}

GLuint Projector::picture() const
{
    return usable ? texture : 0;
}

float Projector::shape() const
{
    return pictureShape;
}

float Projector::brightness() const
{
    return light * light * (3.0f - 2.0f * light);
}

CinemaVisit::CinemaVisit(Photos& ownPhotos)
    : photos(ownPhotos),
      camera(Geometry::Flat, glm::dvec3(0.0), 0.0)
{
}

void CinemaVisit::flipSwitch(Music& music, float volume)
{
    if (stage == Stage::Outside)
    {
        music.playSwitch(volume);
        music.playPowerCut(volume);
        stage = Stage::Pressing;
        time = 0.0;
        showNewest();
    }
    else if (stage == Stage::Dark && time > timeToFail)
    {
        music.playSwitch(volume);
        stage = Stage::PowerOn;
        time = -Music::delay;
    }
}

// Where our eyes are in the seat.
static const double seatedZ = static_cast<double>(Cinema::seatZ) + 0.10;
static double seatedHeight()
{
    return static_cast<double>(Cinema::floorHeight(0.0f, Cinema::seatZ)) + 1.45;
}

void CinemaVisit::goInside()
{
    showNewest();
    enterVoid();

    // We sit already, and look at the middle of the screen, but are free to look around.
    body = Body::Sitting;
    camera.setFloorPlace(0.0, seatedZ);
    camera.setEyeHeight(seatedHeight());
    locked = true;
    holdView(glm::dvec2(0.0), 10.0);
    locked = asking = false;
    screenOn = true;
    straight = 1.0f;
}

void CinemaVisit::showNewest()
{
    index = photos.all().empty() ? 0 : photos.all().size() - 1;
}

void CinemaVisit::enterVoid()
{
    stage = Stage::Void;
    time = 0.0;
    camera = Camera(Geometry::Flat, glm::dvec3(0.0, 0.0, static_cast<double>(Cinema::curtainZ) - 1.2), glm::radians(-8.0));
    walker.stand(camera, Cinema::floorHeight);
    body = Body::Walking;
    screenOn = false;
    straight = 0.0f;
    spot = 0.0f;
    ready = 0;
}

bool CinemaVisit::isUnderWay() const
{
    return stage != Stage::Outside;
}

bool CinemaVisit::isAway() const
{
    return stage == Stage::Void || stage == Stage::Inside || stage == Stage::Leaving;
}

const Camera& CinemaVisit::view() const
{
    return camera;
}

bool CinemaVisit::isSeated() const
{
    return body != Body::Walking;
}

bool CinemaVisit::hasPower() const
{
    return stage == Stage::Outside || stage == Stage::Pressing || (stage == Stage::PowerOn && time > 0.0);
}

bool CinemaVisit::hasComeBack()
{
    return std::exchange(cameBack, false);
}

bool CinemaVisit::holdsUs() const
{
    return stage == Stage::Entering;
}

float CinemaVisit::loudness() const
{
    // Nothing at all in the dark, and then it slowly begins with the lamp above the seat.
    return isAway() ? (stage == Stage::Void ? 0.0f : screenOn ? 0.8f : 0.45f) : 0.0f;
}

// Old lamps that lose their power. From 0 for light to 1 for none.
static float flickerAt(double part)
{
    const double changes[][2] = {{0.07, 1.0}, {0.16, 0.25}, {0.30, 1.0}, {0.38, 0.55}, {0.58, 1.0}, {0.66, 0.75}};
    for (const auto& [until, dark] : changes)
    {
        if (part < until)
        {
            return static_cast<float>(dark);
        }
    }
    return 1.0f;
}

// The same lamps when they get it back. There is light from the first moment on.
static float wakingAt(double part)
{
    const double changes[][2] = {{0.14, 0.30}, {0.34, 1.0}, {0.50, 0.10}, {0.66, 0.85}};
    for (const auto& [until, dark] : changes)
    {
        if (part < until)
        {
            return static_cast<float>(dark);
        }
    }
    return 0.0f;
}

CinemaVisit::Shown CinemaVisit::show(Curtain curtain, const Camera& worldCamera, double seconds)
{
    Shown shown;
    if (stage == Stage::Outside || stage == Stage::Pressing || isAway())
    {
        return shown;
    }
    if (stage == Stage::PowerOn)
    {
        shown.outage = time < 0.0 ? 1.0f : wakingAt(time / timeToWake);
    }
    else
    {
        shown.outage = stage == Stage::Dark ? flickerAt(time / timeToFail) : 1.0f;
    }

    // It hangs there as soon as it is dark for the first time, and is gone with the first light. When
    // we come back that is at once.
    const bool hangs = stage == Stage::PowerOn ? time < 0.0 : stage != Stage::Dark || time > timeToFail;
    if (!hangs)
    {
        return shown;
    }
    const glm::vec3 eye = eyeBefore(curtain, worldCamera);
    const float distance = glm::length(glm::vec2(eye.x, eye.z));
    const float wanted = 0.72f * (1.0f - glm::smoothstep(0.7f, 2.4f, distance));
    curtainOpen += (wanted - curtainOpen) * (1.0f - std::exp(-4.0f * static_cast<float>(seconds)));
    curtain.open = curtainOpen;
    curtain.light = stage == Stage::Dark ? static_cast<float>(glm::smoothstep(timeToFail + 0.4, timeToFail + 3.0, time)) : 1.0f;
    curtain.light *= 0.88f + 0.12f * static_cast<float>(std::sin(1.4 * time));  // as if it was breathing
    shown.curtain = curtain;

    if (stage == Stage::Dark && time > timeToFail + timeToHang && std::abs(eye.x) < 1.3f && eye.z < 0.75f)
    {
        stage = Stage::Entering;
        touched = false;
        time = 0.0;
    }
    if (stage == Stage::Entering)
    {
        shown.black = static_cast<float>(glm::smoothstep(0.0, timeToEnter, time));
    }
    return shown;
}

void CinemaVisit::getReady()
{
    // One after the other, so that the steps and the sound go on in between. All of it takes a
    // moment, and nobody can see that now.
    if (ready == 0)
    {
        cinema = cinema ? std::move(cinema) : std::make_unique<Cinema>();
    }
    else if (ready == 1)
    {
        caption = caption ? std::move(caption) : std::make_unique<Caption>();
        overlay = overlay ? std::move(overlay) : std::make_unique<Overlay>();
        caption->show(photos, index);
    }
    ++ready;  // then draw() shows it for the first time, still in black
}

void CinemaVisit::update(const Input& input, double seconds, Music& music, float volume)
{
    time += std::min(seconds, 0.05);
    const auto enter = [this](Stage next)
    {
        stage = next;
        time = 0.0;
    };
    if (stage == Stage::Pressing && time > Music::delay)
    {
        enter(Stage::Dark);
        curtainOpen = 0.0f;
    }
    else if (stage == Stage::Entering && !touched)
    {
        touched = true;
        music.playCloth(volume);
    }
    else if (stage == Stage::Entering && time > timeToEnter)
    {
        enterVoid();
    }
    else if (stage == Stage::Void)
    {
        if (time > 0.15)
        {
            getReady();
        }
        if (ready > 4)
        {
            enter(Stage::Inside);
        }
    }
    else if (stage == Stage::Leaving)
    {
        // The switch takes a moment to be heard, so it begins before we are back.
        if (!switched && time > timeToLeave - Music::delay)
        {
            switched = true;
            music.playSwitch(volume);
        }
        if (time > timeToLeave)
        {
            enter(Stage::PowerOn);
            cameBack = true;
            projector.stop();
        }
    }
    else if (stage == Stage::PowerOn && time > timeToWake)
    {
        enter(Stage::Outside);
    }

    if (stage != Stage::Void && stage != Stage::Inside)
    {
        return;
    }
    projector.update(index < photos.all().size() ? photos.all()[index].path : std::string(), screenOn, seconds);
    if (stage == Stage::Void && body != Body::Walking)
    {
        return;
    }
    if (stage == Stage::Void)
    {
        // Our feet go on, but there is no place that we could get to.
        const glm::dvec3 place = camera.floorOffset();
        walk(input, seconds, music, volume);
        camera.setFloorPlace(place.x, place.z);
        return;
    }
    caption->show(photos, index);
    straight = std::clamp(straight + static_cast<float>(seconds) * (body == Body::Walking ? -1.0f / 0.6f : 1.0f / 1.4f), 0.0f, 1.0f);
    const float goal = screenOn ? 0.0f : 1.0f;
    spot += std::clamp(goal - spot, -static_cast<float>(seconds) / 1.6f, static_cast<float>(seconds) / 1.0f);

    if (body == Body::Walking)
    {
        camera.turn(input.look.x, input.look.y);
    }
    else
    {
        holdView(input.look, seconds);
    }
    if (body == Body::Walking)
    {
        walk(input, seconds, music, volume);
    }
    else
    {
        sit(input, seconds, music, volume);
    }

    const double seatHeight = static_cast<double>(Cinema::floorHeight(0.0f, Cinema::seatZ));

    // We walk up to it with our eyes on the screen, so looking over its back is enough.
    const bool aims = body == Body::Walking && camera.looksAt(glm::dvec4(0.0, seatHeight + 1.5, static_cast<double>(Cinema::seatZ), 1.0), 1.3, 5.0);
    const float glow = aims ? 1.0f : body == Body::Walking ? 0.3f + 0.2f * static_cast<float>(std::sin(3.0 * time)) : 0.15f;
    seatGlow += (glow - seatGlow) * (1.0f - std::exp(-9.0f * static_cast<float>(seconds)));
    if (aims && input.leftClick)
    {
        body = Body::SittingDown;
        sitting = 0.0;
        seated = false;
        locked = asking = false;
    }
    // Nobody has to hit the gap exactly: beside it we slip in, too.
    const glm::dvec3 here = camera.floorOffset();
    const double toCurtain = static_cast<double>(Cinema::curtainZ) - here.z;
    if (body == Body::Walking && (toCurtain < 0.3 || (toCurtain < 0.95 && std::abs(here.x) < 1.9)))
    {
        enter(Stage::Leaving);
        switched = false;
        music.playCloth(volume);
    }
}

void CinemaVisit::walk(const Input& input, double seconds, Music& music, float volume)
{
    walker.update(camera, input.steps, Cinema::floorHeight, seconds);
    footsteps.update(walker.motion(), seconds, Ground::Carpet, music, volume);

    const glm::dvec3 place = camera.floorOffset();
    const glm::dvec2 allowed = Cinema::walkable({place.x, place.z});
    if (allowed != glm::dvec2(place.x, place.z))
    {
        camera.setFloorPlace(allowed.x, allowed.y);
    }
}

void CinemaVisit::sit(const Input& input, double seconds, Music& music, float volume)
{
    const double timeToSit = 1.2;
    sitting += seconds;
    if (locked ? input.unlock : input.lock)
    {
        locked = !locked;
        asking = false;
        music.playSwitch(0.4f * volume);
    }
    if (body == Body::SittingDown)
    {
        if (!seated && sitting > 0.45 * timeToSit)
        {
            seated = true;
            music.playSeat(volume);
        }
        if (!screenOn && sitting > 0.8 * timeToSit)
        {
            screenOn = true;
            music.playShutter(volume);  // the projector starts
        }

        // Glide there, while holdView() turns us to the middle of the screen.
        const double part = 1.0 - std::exp(-(1.0 + 7.0 * std::min(sitting / timeToSit, 1.0)) * seconds);
        const glm::dvec3 place = camera.floorOffset();
        camera.setFloorPlace(place.x * (1.0 - part), glm::mix(place.z, seatedZ, part));
        camera.setEyeHeight(glm::mix(camera.eyeHeight(), seatedHeight(), part));
        if (sitting > timeToSit)
        {
            body = Body::Sitting;
        }
        return;
    }

    const int step = input.wheel + (input.leftClick ? 1 : 0) - (input.rightClick ? 1 : 0);  // left is for older ones
    if (step != 0)
    {
        asking = false;
        change(step, music, volume);
    }
    else if (asking && (input.yes || input.no))
    {
        asking = false;
        if (input.yes)
        {
            deleteShown(music, volume);
        }
    }
    else if (input.askToDelete && locked && index < photos.all().size())
    {
        asking = true;
    }
    if (!locked && input.steps.direction != glm::dvec3(0.0))
    {
        // In front of the seat, on our feet.
        camera.setFloorPlace(0.0, static_cast<double>(Cinema::seatZ) - 1.1);
        walker.stand(camera, Cinema::floorHeight);
        body = Body::Walking;
        music.playSeat(0.6f * volume);
    }
}

void CinemaVisit::holdView(const glm::dvec2& look, double seconds)
{
    if (!locked)
    {
        camera.turn(look.x, look.y);
        return;
    }

    // How far the middle of the screen is from where we look.
    const glm::dmat4 fromCamera = glm::inverse(camera.view());
    const glm::dvec3 ahead = -glm::dvec3(fromCamera[2]);
    const glm::dvec3 toScreen = glm::dvec3(Cinema::screenMiddle) - glm::dvec3(fromCamera[3]);
    const double yaw = std::atan2(-toScreen.x, -toScreen.z) - std::atan2(-ahead.x, -ahead.z);
    const double pitch = std::atan2(toScreen.y, std::hypot(toScreen.x, toScreen.z)) - std::asin(std::clamp(ahead.y, -1.0, 1.0));
    const double speed = body == Body::SittingDown ? 1.0 + 7.0 * std::min(sitting / 1.2, 1.0) : 8.0;
    const double part = 1.0 - std::exp(-speed * seconds);
    camera.turn(std::remainder(yaw, glm::two_pi<double>()) * part, pitch * part);
}

void CinemaVisit::change(int step, Music& music, float volume)
{
    const int count = static_cast<int>(photos.all().size());
    if (count < 2)
    {
        return;
    }

    // A positive step leads to older ones, and after the oldest one comes the newest again.
    index = static_cast<std::size_t>(((static_cast<int>(index) - step) % count + count) % count);
    music.playShutter(volume);
}

void CinemaVisit::deleteShown(Music& music, float volume)
{
    photos.remove(index);
    index = index > 0 ? index - 1 : 0;  // the one before it
    music.playShutter(volume);
}

bool CinemaVisit::isLocked() const
{
    return stage == Stage::Inside && body != Body::Walking && locked;
}

bool CinemaVisit::isAsking() const
{
    return isLocked() && asking;
}

void CinemaVisit::draw(int width, int height)
{
    if (!cinema || (stage == Stage::Void && ready < 3))
    {
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    const float lamp = spot * spot * (3.0f - 2.0f * spot);
    Cinema::Show show;
    show.picture = projector.picture();
    show.shape = projector.shape();
    show.brightness = projector.brightness();
    show.caption = caption ? caption->picture() : 0;
    show.seatGlow = seatGlow;
    show.spot = lamp;
    show.straight = straight * straight * (3.0f - 2.0f * straight);
    show.handleLight = screenOn ? 0.15f + 0.75f * lamp : 0.90f * lamp;  // dimmer once there is a picture to look at
    show.fade = stage == Stage::Void ? 0.0f : stage == Stage::Inside ? 1.0f : static_cast<float>(1.0 - glm::smoothstep(0.0, timeToLeave, time));
    cinema->draw(camera, show, width, height);
    if (stage == Stage::Inside && body == Body::Sitting && index < photos.all().size())
    {
        // The same number as on the display beside us.
        const std::string note = std::to_string(index + 1) + "/" + std::to_string(photos.all().size());
        const std::string question = !asking ? "" : isVideo(photos.all()[index].path) ? "Do you want to delete this video?" : "Do you want to delete this photo?";
        overlay->draw(note, question, "[enter] delete  [esc] keep", width, height);
    }
}
