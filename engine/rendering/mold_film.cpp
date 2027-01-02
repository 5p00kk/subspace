#include "engine/rendering/mold_film.hpp"

#include "engine/core/uniforms.hpp"

#include <algorithm>
#include <cstdio>

namespace engine
{

static const int videoWidth = 1920;
static const int videoHeight = 1200;  // the shape of the big screen
static const int stepsPerPicture = 8;
static const double shortestWait = 1.0 / 31.0;  // seconds; more pictures than that are too much work

// Fine threads need more data than the picture of a window. Every waiting picture takes 9 MB of memory.
static Recorder::Format filmFormat()
{
    Recorder::Format format;
    format.name = "mold";
    format.width = videoWidth;
    format.height = videoHeight;
    format.longestQueue = 5;
    format.quality = 20;
    format.megabitsPerSecond = 24;
    format.threads = 3;
    return format;
}

MoldFilm::MoldFilm(const std::string& folder)
    : recorder(folder, {}, filmFormat()),
      programs({"fullscreen.vert"}, {"look.glsl", "physarum_lab.glsl", "physarum_light.glsl", "physarum_film.frag"})
{
    glGenFramebuffers(1, &framebuffer);
}

MoldFilm::~MoldFilm()
{
    glDeleteTextures(1, &picture);
    glDeleteFramebuffers(1, &framebuffer);
}

void MoldFilm::start(const Physarum& mold)
{
    recorder.start(videoWidth, videoHeight, 0.0);
    if (!recorder.recording())
    {
        return;
    }
    glGenTextures(1, &picture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, picture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, videoWidth, videoHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    lastAge = mold.age();
    wait = 0.0;
}

void MoldFilm::stop()
{
    recorder.stop();
    glDeleteTextures(1, &picture);
    picture = 0;
}

bool MoldFilm::isRunning() const
{
    return recorder.recording();
}

void MoldFilm::update(const Physarum& mold, const MoldColor& color, double seconds)
{
    const std::string latest = recorder.status(0.0);
    messageAge = latest == message ? messageAge + seconds : 0.0;
    message = latest;
    wait = std::max(wait - seconds, 0.0);
    lastAge = std::min(lastAge, mold.age());  // it may have begun anew
    if (!isRunning() || wait > 0.0 || mold.age() - lastAge < stepsPerPicture || !recorder.hasRoom())
    {
        return;
    }
    lastAge = mold.age();
    wait = shortestWait;

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    paint(mold, color, {videoWidth, videoHeight});
    recorder.addPicture(framebuffer);
}

void MoldFilm::paint(const Physarum& mold, const MoldColor& color, const glm::ivec2& size)
{
    glViewport(0, 0, size.x, size.y);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    const GLuint program = programs.use(Look::Simple);  // it has only this one
    setTexture(program, "trail", 1, GL_TEXTURE_2D, mold.picture());
    setUniform(program, "moldEmpty", color.empty);
    setUniform(program, "moldSome", color.some);
    setUniform(program, "moldMost", color.most);
    screen.draw();
}

Picture MoldFilm::photo(const Physarum& mold, const MoldColor& color)
{
    // More than this takes too much memory and space on the disk.
    const glm::ivec2 size = mold.size().x > 3840 ? glm::ivec2(3840, 2400) : mold.size();
    GLuint target = 0;
    GLuint place = 0;
    glGenRenderbuffers(1, &target);
    glBindRenderbuffer(GL_RENDERBUFFER, target);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, size.x, size.y);
    glGenFramebuffers(1, &place);
    glBindFramebuffer(GL_FRAMEBUFFER, place);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, target);
    paint(mold, color, size);
    Picture result = readScreen(size.x, size.y);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &place);
    glDeleteRenderbuffers(1, &target);
    return result;
}

std::string MoldFilm::news() const
{
    if (isRunning())
    {
        const int length = static_cast<int>(recorder.length());
        char text[32];
        std::snprintf(text, sizeof(text), "RECORDED %d:%02d", length / 60, length % 60);
        return text;
    }
    return messageAge < 10.0 ? message.substr(0, message.find('\n')) : std::string();
}

double MoldFilm::length() const
{
    return recorder.length();
}

std::string MoldFilm::takeSaved()
{
    return recorder.takeSaved();
}

} // namespace engine
