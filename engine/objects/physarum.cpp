#include "engine/objects/physarum.hpp"

#include "engine/core/uniforms.hpp"

#include <algorithm>
#include <stdexcept>

namespace engine
{

static const int agentsPerRow = 4096;  // must match physarum_mark.vert

static GLuint makeTexture(GLint format, const glm::ivec2& size, GLenum filter)
{
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, format, size.x, size.y, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(filter));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_NEAREST ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

static void makeMipmaps(GLuint texture)
{
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGenerateMipmap(GL_TEXTURE_2D);
}

static int rowsFor(int agentCount)
{
    return (agentCount + agentsPerRow - 1) / agentsPerRow;
}

Physarum::Physarum(const glm::ivec2& size)
    : startPrograms({"fullscreen.vert"}, {"physarum_random.glsl", "physarum_start.frag"}),
      movePrograms({"fullscreen.vert"}, {"physarum_random.glsl", "physarum_move.frag"}),
      markPrograms({"physarum_mark.vert"}, {"physarum_mark.frag"}),
      spreadPrograms({"fullscreen.vert"}, {"physarum_spread.frag"}),
      levelPrograms({"fullscreen.vert"}, {"physarum_level.frag"}),
      paintPrograms({"fullscreen.vert"}, {"physarum_paint.frag"}),
      cells(size),
      random(std::random_device()())
{
    glGenFramebuffers(1, &framebuffer);
    glGenQueries(1, &timer);
    allocate();
    restart(rules);
}

Physarum::~Physarum()
{
    release();
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteQueries(1, &timer);
}

void Physarum::allocate()
{
    const int most = static_cast<int>(mostAgents * static_cast<float>(cells.x) * static_cast<float>(cells.y));
    for (int i = 0; i < 2; ++i)
    {
        agents[i] = makeTexture(GL_RGBA32F, {agentsPerRow, rowsFor(most)}, GL_NEAREST);
        trails[i] = makeTexture(GL_RG16F, cells, GL_LINEAR);
    }
    marks = makeTexture(GL_RG8, cells, GL_LINEAR);
    levels = makeTexture(GL_RG32F, glm::max(cells / 4, 1), GL_LINEAR_MIPMAP_NEAREST);
    shown = makeTexture(GL_R8, cells, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);
    if (glGetError() == GL_OUT_OF_MEMORY)
    {
        throw std::runtime_error("the graphics card has not enough memory for so many cells");
    }
}

void Physarum::release()
{
    glDeleteTextures(2, agents);
    glDeleteTextures(2, trails);
    for (const GLuint* texture : {&marks, &levels, &shown})
    {
        glDeleteTextures(1, texture);
    }
}

int Physarum::agentCount() const
{
    return static_cast<int>(std::clamp(rules.agents, 0.0f, mostAgents) * static_cast<float>(cells.x) * static_cast<float>(cells.y));
}

// Draws into a texture from now on, with one of the programs.
GLuint Physarum::prepare(LookProgram& programs, GLuint target, const glm::ivec2& targetSize)
{
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    glViewport(0, 0, targetSize.x, targetSize.y);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    const GLuint program = programs.use(Look::Simple);  // they have only this one
    setUniform(program, "size", glm::vec2(cells));
    setUniform(program, "moment", static_cast<int>(random() >> 1));
    return program;
}

void Physarum::restart(const PhysarumRules& newRules, const glm::ivec2& size)
{
    if (size != cells)
    {
        release();
        cells = size;
        allocate();
        timePerStep = 4e-3 * static_cast<double>(cells.x) * static_cast<double>(cells.y) / 9e6;  // until we know better
    }
    restart(newRules);
}

void Physarum::restart(const PhysarumRules& newRules)
{
    rules = newRules;
    now = 0;
    steps = 0;
    due = 0.0;

    // Those that are not needed yet get a place as well, for when there shall be more of them.
    const int rows = rowsFor(static_cast<int>(mostAgents * static_cast<float>(cells.x) * static_cast<float>(cells.y)));
    const int moment = static_cast<int>(random() >> 1);
    for (const GLuint target : agents)
    {
        const GLuint program = prepare(startPrograms, target, {agentsPerRow, rows});
        setUniform(program, "moment", moment);  // the same for both
        setUniform(program, "start", static_cast<int>(rules.start));
        setUniform(program, "agentCount", agentCount());
        emptyVertices.draw();
    }
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    for (const GLuint target : {trails[0], trails[1], marks})
    {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    step();
    paint();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Physarum::change(const PhysarumRules& newRules)
{
    rules = newRules;
}

void Physarum::step()
{
    const int next = 1 - now;
    const int count = agentCount();

    // Every agent moves and looks around. The cells are still marked from the step before.
    const GLuint move = prepare(movePrograms, agents[next], {agentsPerRow, rowsFor(count)});
    setTexture(move, "agents", 1, GL_TEXTURE_2D, agents[now]);
    setTexture(move, "trail", 2, GL_TEXTURE_2D, trails[now]);
    setTexture(move, "marks", 3, GL_TEXTURE_2D, marks);
    setUniform(move, "stepLength", rules.speed);
    setUniform(move, "sensorAngle", glm::radians(rules.sensorAngle));
    setUniform(move, "sensorReach", rules.sensorReach);
    setUniform(move, "turn", glm::radians(rules.turn));
    setUniform(move, "strong", glm::vec4(rules.strongReach, rules.strongAngle, rules.strongTurn, rules.strongSpeed));
    setUniform(move, "deposit", rules.deposit);
    setUniform(move, "crowded", rules.crowded);
    setUniform(move, "variety", rules.variety);
    setUniform(move, "enough", rules.enough > 0.0f ? rules.enough : 1e9f);
    emptyVertices.draw();

    // Then each one is a point that is added to its cell.
    const GLuint mark = prepare(markPrograms, marks, cells);
    setTexture(mark, "agents", 1, GL_TEXTURE_2D, agents[next]);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    emptyVertices.draw(count, GL_POINTS);
    glDisable(GL_BLEND);

    const GLuint spread = prepare(spreadPrograms, trails[next], cells);
    setTexture(spread, "trail", 2, GL_TEXTURE_2D, trails[now]);
    setTexture(spread, "marks", 3, GL_TEXTURE_2D, marks);
    setUniform(spread, "deposit", rules.deposit);
    setUniform(spread, "kept", 1.0f - rules.fade);
    setUniform(spread, "loss", rules.loss);
    setUniform(spread, "blur", rules.blur);
    setUniform(spread, "exposure", rules.exposure);
    emptyVertices.draw();

    now = next;
    ++steps;
}

void Physarum::paint()
{
    const GLuint level = prepare(levelPrograms, levels, glm::max(cells / 4, 1));
    setTexture(level, "trail", 2, GL_TEXTURE_2D, trails[now]);
    emptyVertices.draw();
    makeMipmaps(levels);

    const GLuint program = prepare(paintPrograms, shown, cells);
    setTexture(program, "trail", 2, GL_TEXTURE_2D, trails[now]);
    setTexture(program, "levels", 3, GL_TEXTURE_2D, levels);
    setUniform(program, "softness", rules.softness);
    emptyVertices.draw();
    makeMipmaps(shown);
}

void Physarum::grow(double seconds, double stepsPerSecond, double timePerFrame)
{
    if (timed > 0)
    {
        GLint ready = GL_FALSE;
        glGetQueryObjectiv(timer, GL_QUERY_RESULT_AVAILABLE, &ready);
        if (ready != GL_FALSE)
        {
            GLuint64 nanoseconds = 0;
            glGetQueryObjectui64v(timer, GL_QUERY_RESULT, &nanoseconds);
            timePerStep += 0.2 * (1e-9 * static_cast<double>(nanoseconds) / timed - timePerStep);
            timed = 0;
        }
    }

    // What there is no time for is left out, and not made up for later.
    due += std::min(seconds * stepsPerSecond, timePerFrame / std::max(timePerStep, 1e-5));
    const int count = static_cast<int>(due);
    due -= count;
    if (count == 0)
    {
        return;
    }
    const bool measuring = timed == 0;
    if (measuring)
    {
        glBeginQuery(GL_TIME_ELAPSED, timer);
    }
    for (int i = 0; i < count; ++i)
    {
        step();
    }
    paint();
    if (measuring)
    {
        glEndQuery(GL_TIME_ELAPSED);
        timed = count;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

GLuint Physarum::picture() const
{
    return shown;
}

glm::ivec2 Physarum::size() const
{
    return cells;
}

int Physarum::age() const
{
    return steps;
}

} // namespace engine
