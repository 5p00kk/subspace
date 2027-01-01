#include "engine/rendering/cinema.hpp"

#include "engine/core/mesh_data.hpp"
#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine
{

// Units. These must match cinema.glsl.
static const float slope = 0.22f;
static const float slopeBegin = -20.0f;
static const float bend = 300.0f;  // the rows are parts of wide curves around the screen
static const float aisleDistance = 24.0f;
static const float seatScale = 1.25f;  // of our own

// The display of the small device on the left arm of our seat, measured from the foot of the seat.
static const glm::vec3 displayPlace(-0.60f, 1.11f, -0.50f);
static const glm::vec2 displayHalf(0.184f, 0.23f);  // of what is lit; the same shape as the picture from caption.cpp
static const glm::vec3 seatedEye(0.0f, 1.45f, 0.10f);  // as in cinema_visit.cpp

// Its axes: to the right, up, and out of it to our eyes.
static glm::mat3 displayAxes()
{
    const glm::vec3 out = glm::normalize(seatedEye - displayPlace);
    const glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), out));
    return {right, glm::cross(out, right), out};
}

static const float rowDistance = 1.35f;
static const float firstRow = -14.0f;

float Cinema::floorHeight(float x, float z)
{
    const float up = z + x * x / bend - slopeBegin;
    return slope * 0.5f * (up + std::sqrt(up * up + 4.0f));
}

glm::dvec2 Cinema::walkable(glm::dvec2 place)
{
    const double aisle = 1.75;
    const double front = static_cast<double>(firstRow) - 2.2;  // no seats before this

    // Around our seat.
    const glm::dvec2 seat(0.0, static_cast<double>(seatZ));
    const double around = 1.1;  // with the device on its arm
    if (const double away = glm::distance(place, seat); away < around)
    {
        place = seat + around * (away > 1e-6 ? (place - seat) / away : glm::dvec2(0.0, -1.0));
    }

    place.y = std::clamp(place.y, -30.5, static_cast<double>(curtainZ) - (std::abs(place.x) < 0.85 ? 0.0 : 0.8));
    if (place.y > front && std::abs(place.x) > aisle)
    {
        // Out of the seats, the shorter way.
        if (std::abs(place.x) - aisle < place.y - front)
        {
            place.x = std::clamp(place.x, -aisle, aisle);
        }
        else
        {
            place.y = front;
        }
    }
    place.x = std::clamp(place.x, -20.0, 20.0);
    return place;
}

namespace
{

// Kinds of surface, must match cinema_seat.frag.
const float velvet = 0.0f;
const float metal = 1.0f;
const float brass = 2.0f;
const float lamp = 3.0f;
const float wood = 4.0f;
const float copper = 5.0f;

// A box with round edges, which "shape" then bends and puts into its place. "detail" is 0 for sharp
// edges, 1 for simple round ones, and 2 if the sides in between should bend smoothly as well.
template <typename Shape>
void addBox(std::vector<MeshVertex>& vertices, const glm::vec3& half, float round, int detail, float kind, const Shape& shape)
{
    const auto steps = [&](float h)
    {
        const float inner = h - round;
        if (detail == 0)
        {
            return std::vector<float>{-h, h};
        }
        if (detail == 1)
        {
            return std::vector<float>{-h, -inner, inner, h};
        }
        std::vector<float> all = {-h, -inner - 0.70f * round, -inner - 0.35f * round};
        const int between = std::clamp(static_cast<int>(2.0f * inner / 0.055f), 1, 10);
        for (int i = 0; i <= between; ++i)
        {
            all.push_back(glm::mix(-inner, inner, static_cast<float>(i) / static_cast<float>(between)));
        }
        all.insert(all.end(), {inner + 0.35f * round, inner + 0.70f * round, h});
        return all;
    };
    for (int axis = 0; axis < 3; ++axis)
    {
        const int across = (axis + 1) % 3;
        const int up = (axis + 2) % 3;
        const std::vector<float> columns = steps(half[across]);
        const std::vector<float> rows = steps(half[up]);
        for (const float side : {-1.0f, 1.0f})
        {
            const auto corner = [&](std::size_t i, std::size_t k)
            {
                glm::vec3 p(0.0f);
                p[axis] = side * half[axis];
                p[across] = columns[i];
                p[up] = rows[k];
                glm::vec3 normal(0.0f);
                normal[axis] = side;
                if (detail > 0)
                {
                    const glm::vec3 inner = glm::clamp(p, -(half - round), half - round);
                    normal = glm::normalize(p - inner);
                    p = inner + round * normal;
                }

                // Where two small steps along the surface lead tells how it lies once it is bent.
                const glm::vec3 one = glm::normalize(glm::cross(normal, std::abs(normal.y) < 0.8f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f)));
                const glm::vec3 two = glm::cross(normal, one);
                const float e = 0.004f;
                const glm::vec3 bent = glm::cross(shape(p + e * one) - shape(p - e * one), shape(p + e * two) - shape(p - e * two));
                return MeshVertex{shape(p), 0.0f, glm::normalize(bent), kind};
            };
            std::vector<MeshVertex> corners;
            for (std::size_t i = 0; i < columns.size(); ++i)
            {
                for (std::size_t k = 0; k < rows.size(); ++k)
                {
                    corners.push_back(corner(i, k));
                }
            }
            for (std::size_t i = 0; i + 1 < columns.size(); ++i)
            {
                for (std::size_t k = 0; k + 1 < rows.size(); ++k)
                {
                    const std::size_t a = i * rows.size() + k;
                    const std::size_t b = a + rows.size();
                    for (const std::size_t number : {a, b, b + 1, a, b + 1, a + 1})
                    {
                        vertices.push_back(corners[number]);
                    }
                }
            }
        }
    }
}

// Turns around the x axis, so that the top goes backwards.
glm::vec3 leaning(const glm::vec3& v, float lean)
{
    const float c = std::cos(lean);
    const float s = std::sin(lean);
    return {v.x, c * v.y - s * v.z, s * v.y + c * v.z};
}

} // namespace

Cinema::SeatMesh Cinema::makeSeat(int detail, bool ours)
{
    // It faces -z, and its feet are at the origin.
    std::vector<MeshVertex> vertices;
    const int simple = detail > 1 ? 1 : 0;

    // The cushion we sit on: full in the middle, and rolled down in front.
    addBox(vertices, {0.325f, 0.080f, 0.275f}, 0.055f, detail, velvet, [](glm::vec3 v)
    {
        const float x = v.x / 0.325f;
        const float z = v.z / 0.275f;
        const float front = glm::smoothstep(0.25f, 1.0f, -z);
        v.y += (v.y > 0.0f ? 0.022f * (1.0f - x * x) * (1.0f - z * z) : 0.0f) - 0.045f * front * front;
        return glm::vec3(0.0f, 0.435f, -0.065f) + leaning(v, -0.07f);
    });

    // The one for our back. Its sides come forward and hold us, and the head has its own.
    const auto bentBack = [](const glm::vec3& v)
    {
        const float x = v.x / 0.325f;
        return glm::vec3(v.x * (1.0f - 0.05f * glm::smoothstep(0.1f, 0.4f, v.y)), v.y - 0.045f * x * x * glm::smoothstep(0.15f, 0.40f, v.y), v.z - 0.055f * x * x);
    };
    const glm::vec3 backPlace(0.0f, 0.815f, 0.235f);
    const float backLean = 0.17f;
    addBox(vertices, {0.325f, 0.385f, 0.062f}, 0.055f, detail, velvet, [&](glm::vec3 v)
    {
        if (v.z < 0.0f)
        {
            const float low = (v.y + 0.17f) / 0.13f;
            v.z -= 0.022f * std::exp(-low * low) + 0.030f * glm::smoothstep(0.17f, 0.25f, v.y);
        }
        return backPlace + leaning(bentBack(v), backLean);
    });

    // Behind it is a wooden shell, which leaves the velvet free at the top.
    addBox(vertices, {0.318f, 0.315f, 0.014f}, 0.012f, detail, wood, [&](glm::vec3 v)
    {
        v += glm::vec3(0.0f, -0.085f, 0.072f);
        return backPlace + leaning(bentBack(v), backLean);
    });
    addBox(vertices, {0.29f, 0.030f, 0.24f}, 0.0f, 0, metal, [](const glm::vec3& v) { return v + glm::vec3(0.0f, 0.335f, -0.02f); });
    for (const float side : {-1.0f, 1.0f})
    {
        // Each handle is shared with the next seat. It falls off a little in front.
        addBox(vertices, {0.040f, 0.019f, 0.245f}, 0.017f, detail, ours ? brass : wood, [side](glm::vec3 v)
        {
            const float front = glm::smoothstep(0.17f, 0.25f, -v.z);
            v.y -= 0.022f * front * front;
            v.x *= 1.0f - 0.22f * glm::smoothstep(0.0f, 0.245f, v.z);
            return v + glm::vec3(0.375f * side, 0.648f, 0.015f);
        });

        // What carries it gets narrower towards the foot.
        addBox(vertices, {0.022f, 0.29f, 0.190f}, 0.015f, simple, metal, [side](glm::vec3 v)
        {
            v.z *= 0.62f + 0.38f * glm::smoothstep(-0.20f, 0.22f, v.y);
            return v + glm::vec3(0.375f * side, 0.345f, 0.045f);
        });
        addBox(vertices, {0.034f, 0.028f, 0.165f}, 0.010f, simple, metal, [side](const glm::vec3& v) { return v + glm::vec3(0.375f * side, 0.028f, 0.045f); });
    }
    if (detail > 1)
    {
        // A plate for its number.
        addBox(vertices, {0.040f, 0.020f, 0.003f}, 0.002f, 1, brass, [&](glm::vec3 v)
        {
            v += glm::vec3(0.0f, 0.17f, 0.088f);
            return backPlace + leaning(bentBack(v), backLean);
        });
    }
    if (ours)
    {
        // What controls the screen: a little box on the right arm, with one round button.
        addBox(vertices, {0.046f, 0.020f, 0.070f}, 0.012f, 2, brass, [](const glm::vec3& v) { return v + glm::vec3(0.375f, 0.679f, -0.14f); });
        addBox(vertices, {0.020f, 0.011f, 0.020f}, 0.010f, 2, lamp, [](const glm::vec3& v) { return v + glm::vec3(0.375f, 0.704f, -0.14f); });

        // A small device that shows the data of the photo. Its copper case is a little longer below the
        // display, where it has three buttons and a light.
        const glm::mat3 axes = displayAxes();
        const glm::vec3 place = displayPlace / seatScale;
        const glm::vec2 half = displayHalf / seatScale;
        const auto onDevice = [&](const glm::vec3& v) { return place + axes * v; };
        const float chin = 0.014f;
        addBox(vertices, {half.x + 0.011f, half.y + 0.011f + chin, 0.013f}, 0.009f, 2, copper, [&](const glm::vec3& v) { return onDevice(v - glm::vec3(0.0f, chin, 0.0145f)); });
        const float below = -half.y - 0.5f * (0.011f + 2.0f * chin);
        for (const float x : {-0.030f, 0.0f, 0.030f})
        {
            addBox(vertices, {0.010f, 0.0045f, 0.003f}, 0.0025f, 2, metal, [&](const glm::vec3& v) { return onDevice(v + glm::vec3(x, below, 0.0f)); });
        }
        addBox(vertices, {0.0040f, 0.0040f, 0.003f}, 0.0028f, 2, lamp, [&](const glm::vec3& v) { return onDevice(v + glm::vec3(half.x - 0.010f, below, 0.0f)); });

        // A bent tube carries it, from a clamp around the arm of the seat to a joint at its back.
        const glm::vec3 joint = onDevice({0.0f, -0.02f, -0.036f});
        const glm::vec3 clamp(-0.424f, 0.655f, -0.080f);
        addBox(vertices, {0.018f, 0.018f, 0.018f}, 0.012f, 2, copper, [&](const glm::vec3& v) { return onDevice(v + glm::vec3(0.0f, -0.02f, -0.034f)); });
        addBox(vertices, {0.052f, 0.027f, 0.022f}, 0.006f, 2, copper, [](const glm::vec3& v) { return v + glm::vec3(-0.380f, 0.648f, -0.080f); });
        const auto addTube = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, float thick, float kind)
        {
            addBox(vertices, {thick, 0.5f, thick}, 0.95f * thick, 2, kind, [&, thick](const glm::vec3& v)
            {
                const float t = v.y + 0.5f;
                const float u = 1.0f - t;
                const glm::vec3 way = glm::normalize(u * u * (b - a) + 2.0f * u * t * (c - b) + t * t * (d - c));
                const glm::vec3 aside = glm::normalize(glm::cross(way, glm::vec3(0.3f, 0.1f, 1.0f)));
                return u * u * u * a + 3.0f * u * u * t * b + 3.0f * u * t * t * c + t * t * t * d + v.x * aside + v.z * glm::cross(aside, way);
            });
        };
        addTube(clamp, clamp + glm::vec3(-0.15f, -0.05f, -0.06f), joint + axes * glm::vec3(-0.02f, -0.30f, -0.10f), joint, 0.0085f, copper);

        // Its cable hangs loosely next to that.
        const glm::vec3 socket = onDevice({-0.05f, -half.y + 0.01f, -0.026f});
        addTube(socket, socket + axes * glm::vec3(-0.01f, -0.08f, -0.05f), glm::vec3(-0.50f, 0.50f, -0.18f), glm::vec3(-0.392f, 0.610f, -0.11f), 0.0032f, metal);
    }

    SeatMesh mesh;
    mesh.count = static_cast<GLsizei>(vertices.size());
    glGenVertexArrays(1, &mesh.vertexArray);
    glGenBuffers(1, &mesh.vertices);
    glGenBuffers(1, &mesh.places);
    glBindVertexArray(mesh.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vertices);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(MeshVertex)), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<const void*>(offsetof(MeshVertex, normal)));
    glBindBuffer(GL_ARRAY_BUFFER, mesh.places);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
    glVertexAttribDivisor(2, 1);  // the same for a whole seat
    glBindVertexArray(0);
    return mesh;
}

void Cinema::drawSeats(const SeatMesh& mesh, const std::vector<glm::vec4>& places)
{
    if (places.empty())
    {
        return;
    }
    glBindVertexArray(mesh.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.places);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(places.size() * sizeof(glm::vec4)), places.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.count, static_cast<GLsizei>(places.size()));
}

Cinema::Cinema()
    : hallPrograms({"cinema.glsl", "cloth.glsl", "cinema_hall.vert"}, {"look.glsl", "cinema.glsl", "cinema_light.glsl", "cloth.glsl", "cinema_surfaces.glsl", "cinema_hall.frag"}),
      seatPrograms({"cinema_seat.vert"}, {"look.glsl", "cinema.glsl", "cinema_light.glsl", "cinema_seat.frag"}),
      handlePrograms({"cinema.glsl", "cinema_handles.vert"}, {"look.glsl", "cinema.glsl", "cinema_light.glsl", "cinema_handles.frag"}),
      airPrograms({"fullscreen.vert"}, {"look.glsl", "cinema.glsl", "cinema_light.glsl", "cinema_air.frag"}),
      nearSeat(makeSeat(2, false)),
      farSeat(makeSeat(1, false)),
      ourSeat(makeSeat(2, true))
{
    std::vector<glm::vec4> lamps;

    // To the sides they go on until it is too dark to see them.
    const int rowCount = 16;
    const int blocks = 4;  // to each side
    const int lampBlocks = 11;  // their lamps can be seen much farther
    const int inBlock = 26;
    const float seatDistance = 0.75f;
    for (int row = 0; row < rowCount; ++row)
    {
        for (int block = -lampBlocks; block < lampBlocks; ++block)
        {
            for (int i = 0; i < inBlock; ++i)
            {
                const float x = aisleDistance * (static_cast<float>(block) + 0.5f) + seatDistance * (static_cast<float>(i) - 0.5f * static_cast<float>(inBlock - 1));
                const float z = firstRow + rowDistance * static_cast<float>(row) - x * x / bend;
                const glm::vec4 seat(x, floorHeight(x, z), z, std::atan(2.0f * x / bend));
                lamps.push_back(seat);
                if (block >= -blocks && block < blocks)
                {
                    seats.push_back(seat);
                }
            }
        }
    }

    glGenVertexArrays(1, &lampArray);
    glGenBuffers(1, &lampPlaces);
    glBindVertexArray(lampArray);
    glBindBuffer(GL_ARRAY_BUFFER, lampPlaces);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(lamps.size() * sizeof(glm::vec4)), lamps.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
    glVertexAttribDivisor(2, 1);
    glBindVertexArray(0);
    lampCount = static_cast<GLsizei>(lamps.size());

    const std::uint8_t pixel[] = {190, 180, 160};
    glGenTextures(1, &white);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, white);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, pixel);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
}

Cinema::~Cinema()
{
    for (const SeatMesh* mesh : {&nearSeat, &farSeat, &ourSeat})
    {
        glDeleteVertexArrays(1, &mesh->vertexArray);
        glDeleteBuffers(1, &mesh->vertices);
        glDeleteBuffers(1, &mesh->places);
    }
    glDeleteVertexArrays(1, &lampArray);
    glDeleteBuffers(1, &lampPlaces);
    glDeleteTextures(1, &white);
}

Cinema::Lens Cinema::straightened(const Camera& camera, const Show& show, float aspect)
{
    Lens lens;
    lens.view = glm::mat4(camera.view());
    const glm::mat4 fromCamera = glm::inverse(lens.view);
    const glm::vec3 eye(fromCamera[3]);
    const glm::vec3 toScreen = screenMiddle - eye;
    const float away = std::acos(std::clamp(glm::dot(glm::normalize(toScreen), -glm::vec3(fromCamera[2])), -1.0f, 1.0f));
    const float amount = show.straight * (1.0f - glm::smoothstep(glm::radians(7.0f), glm::radians(44.0f), away));

    // The photo, with a little of the hall around it.
    const glm::vec2 most(23.5f, 13.2f);  // must match photoHalf in cinema.glsl
    const float shape = show.picture != 0 ? show.shape : 16.0f / 9.0f;
    const glm::vec2 photo(std::min(most.x, most.y * shape), std::min(most.y, most.x / shape));
    const float ahead = std::max(-toScreen.z, 1.0f);
    const float fitting = std::clamp(1.07f * std::max(photo.y, photo.x / aspect) / ahead, 0.25f, 1.2f);

    const float tall = glm::mix(tanHalfView, fitting, amount);
    const float up = amount * std::atan2(toScreen.y, ahead);
    lens.halfView = tall * glm::vec2(aspect, 1.0f);
    lens.shift = std::tan(up);
    lens.view = glm::rotate(glm::mat4(1.0f), up, glm::vec3(1.0f, 0.0f, 0.0f)) * lens.view;
    lens.projection = glm::perspective(2.0f * std::atan(tall), aspect, 0.05f, 300.0f);
    lens.projection[2][1] = lens.shift / tall;
    return lens;
}

void Cinema::draw(const Camera& camera, const Show& show, int width, int height)
{
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const Lens lens = straightened(camera, show, aspect);
    const glm::mat4& view = lens.view;
    const glm::mat4 worldFromCamera = glm::inverse(view);
    const auto prepare = [&](LookProgram& programs)
    {
        const GLuint program = programs.use(Look::Simple);  // the same for all of them
        setUniform(program, "view", view);
        setUniform(program, "projection", lens.projection);
        setUniform(program, "worldFromCamera", worldFromCamera);
        setUniform(program, "eye", glm::vec3(worldFromCamera[3]));
        setUniform(program, "halfView", lens.halfView);
        setUniform(program, "lensShift", lens.shift);
        setUniform(program, "pictureShape", show.picture != 0 ? show.shape : 16.0f / 9.0f);
        setUniform(program, "brightness", show.brightness);
        setUniform(program, "seatGlow", show.seatGlow);
        setUniform(program, "fade", show.fade);
        setTexture(program, "picture", 1, GL_TEXTURE_2D, show.picture != 0 ? show.picture : white);
        setUniform(program, "spot", show.spot);
        setTexture(program, "caption", 2, GL_TEXTURE_2D, show.caption);
        return program;
    };

    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    // Only those that we can see, and the ones close by with rounder edges.
    std::vector<glm::vec4> close;
    std::vector<glm::vec4> others;
    for (const glm::vec4& seat : seats)
    {
        const glm::vec3 place(view * glm::vec4(seat.x, seat.y + 0.6f, seat.z, 1.0f));
        const float margin = 1.5f;
        if (place.z < margin && std::abs(place.x) < lens.halfView.x * std::max(-place.z, 0.0f) + margin)
        {
            (glm::length(place) < 6.5f ? close : others).push_back(seat);
        }
    }

    // The nearest first, so that nothing is spent on what they hide.
    const auto nearer = [&](const glm::vec4& one, const glm::vec4& other)
    {
        const glm::vec3 from(worldFromCamera[3]);
        return glm::distance(glm::vec3(one), from) < glm::distance(glm::vec3(other), from);
    };
    std::sort(close.begin(), close.end(), nearer);
    std::sort(others.begin(), others.end(), nearer);
    const GLuint seatProgram = prepare(seatPrograms);
    setUniform(seatProgram, "scale", seatScale);
    setUniform(seatProgram, "handleLight", 0.0f);  // ours has a button there
    drawSeats(ourSeat, {glm::vec4(0.0f, floorHeight(0.0f, seatZ), seatZ, 0.0f)});
    setUniform(seatProgram, "scale", 1.0f);
    setUniform(seatProgram, "handleLight", show.handleLight);
    drawSeats(nearSeat, close);
    drawSeats(farSeat, others);

    // The floor, the wall with the screen, both parts of the curtain and the display; must match cinema_hall.vert.
    const GLuint hall = prepare(hallPrograms);
    const glm::mat3 axes = displayAxes();
    setUniform(hall, "captionMiddle", glm::vec3(0.0f, floorHeight(0.0f, seatZ), seatZ) + displayPlace);
    setUniform(hall, "captionRight", axes[0]);
    setUniform(hall, "captionUp", axes[1]);
    setUniform(hall, "captionHalf", displayHalf);
    const int corners[] = {6 * 120 * 120, 6, 6 * 400 * 30, 6 * 120, 6};
    for (int part = 0; part < 5; ++part)
    {
        setUniform(hall, "part", part);
        emptyVertices.draw(corners[part]);
    }

    // Light is added to all of it: first the lamps on the handles, then what is in the air.
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    if (show.handleLight > 0.0f)
    {
        const GLuint handles = prepare(handlePrograms);
        setUniform(handles, "pixel", 2.0f * lens.halfView.y / static_cast<float>(height));
        setUniform(handles, "handleLight", show.handleLight);
        glDepthMask(GL_FALSE);
        glBindVertexArray(lampArray);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, lampCount);
        glDepthMask(GL_TRUE);
    }
    prepare(airPrograms);
    glDisable(GL_DEPTH_TEST);
    emptyVertices.draw();
    glDisable(GL_BLEND);
}

} // namespace engine
