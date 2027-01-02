#pragma once

#include "engine/core/geometry.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/line_mesh.hpp"
#include "engine/objects/terminal.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Draws white lines and dots on black, for the glitch look.
class LinePainter
{
public:
    LinePainter();
    ~LinePainter();
    LinePainter(const LinePainter&) = delete;
    LinePainter& operator=(const LinePainter&) = delete;

    // Where the lines are, and where we see them from.
    struct Place
    {
        Geometry geometry = Geometry::Flat;
        glm::mat4 projection{1.0f};
        glm::mat4 model{1.0f};      // its own place -> world
        glm::mat4 modelView{1.0f};  // and -> camera
        float scale = 1.0f;
        float yaw = 0.0f;
        glm::vec2 size{1.0f};       // of the picture, in pixels
        float fadeEnd = 0.0f;       // units; farther away there are none, or 0 to see them all

        // While space bends, see project.glsl.
        float bentRadius = 0.0f;
        glm::mat4 bentView{1.0f};
        glm::mat4 bentModelView{1.0f};
        bool rigid = false;
    };

    // "thickness" is compared to the height of the picture. Solid things come first, because lines hide nothing.
    void drawLines(const LineMesh& mesh, const Place& place, float thickness);
    void drawDots(const LineMesh& mesh, const Place& place);

    // The same lines with a black edge, over everything else.
    void drawInFront(const LineMesh& mesh, const Place& place, float thickness);

    // A terminal is only a black cube with a keyboard here.
    void drawTerminal(const TerminalState& state, const Place& place);

private:
    static void setPlace(GLuint program, const Place& place);

    LookProgram linePrograms;
    LookProgram dotPrograms;
    LookProgram cubePrograms;
    Mesh cube;
    LineMesh cubeEdges;
};

} // namespace engine
