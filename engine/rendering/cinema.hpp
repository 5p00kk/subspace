#pragma once

#include "engine/core/camera.hpp"
#include "engine/core/empty_vertices.hpp"
#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"

#include <glm/glm.hpp>

#include <vector>

namespace engine
{

// A huge dark hall with a screen ahead, along -z, and red velvet seats without end. The aisle in
// the middle leads from a gap in the curtain at the back down to a seat of our own. Only in flat space, in units.
class Cinema
{
public:
    Cinema();
    ~Cinema();
    Cinema(const Cinema&) = delete;
    Cinema& operator=(const Cinema&) = delete;

    struct Show
    {
        GLuint picture = 0;       // needs mipmaps and sRGB colours; 0 for an empty white screen
        float shape = 1.0f;       // how wide it is compared to its height
        GLuint caption = 0;       // on the device on our seat, with mipmaps and from the bottom row up; only red counts
        float brightness = 1.0f;  // of the projector, from 0 to 1
        float spot = 0.0f;        // the lamp above our seat, from 0 to 1
        float handleLight = 0.0f; // the small lamps on the handles of all other seats
        float seatGlow = 0.0f;    // from 0 to 1, how brightly the button on our seat shines
        float straight = 0.0f;    // from 0 to 1, see straightened()
        float fade = 1.0f;        // of everything; at 0 nothing is seen
    };
    void draw(const Camera& camera, const Show& show, int width, int height);

    static constexpr float seatZ = -3.0f;     // our seat, in the middle of the aisle
    static constexpr float curtainZ = 9.0f;
    static constexpr glm::vec3 screenMiddle{0.0f, 17.0f, -34.0f};
    static float floorHeight(float x, float z);  // it rises towards the back

    // The nearest place where we can walk: the aisle, and the free floor in front of the screen.
    static glm::dvec2 walkable(glm::dvec2 place);

private:
    // How we see the hall: from where, and through what.
    struct Lens
    {
        glm::mat4 view;
        glm::mat4 projection;
        glm::vec2 halfView;        // of the picture, one unit ahead
        float shift = 0.0f;        // how far up the middle of it is moved there
    };

    // From our seat we look up at the screen, which would make it narrower at the top. Photographers
    // of tall houses have the same trouble. Like them we hold the camera level and move the lens up
    // instead, and choose one that the photo just fits into. Show::straight says how much, and it fades away as we look elsewhere.
    static Lens straightened(const Camera& camera, const Show& show, float aspect);

    struct SeatMesh
    {
        GLuint vertexArray = 0;
        GLuint vertices = 0;
        GLuint places = 0;  // where each one stands, and which way it faces
        GLsizei count = 0;
    };
    static SeatMesh makeSeat(int detail, bool ours);
    static void drawSeats(const SeatMesh& mesh, const std::vector<glm::vec4>& places);

    LookProgram hallPrograms;
    LookProgram seatPrograms;
    LookProgram handlePrograms;
    LookProgram airPrograms;
    EmptyVertices emptyVertices;
    SeatMesh nearSeat;
    SeatMesh farSeat;
    SeatMesh ourSeat;
    std::vector<glm::vec4> seats;
    GLuint lampArray = 0;   // the lamps on the handles
    GLuint lampPlaces = 0;
    GLsizei lampCount = 0;
    GLuint white = 0;  // the empty screen
};

} // namespace engine
