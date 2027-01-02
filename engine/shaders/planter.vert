// The planter in the lab, made without any vertex data: a case of steel, the soil in it, and the grass. Joined after
// project.glsl, lab_size.glsl and planter_soil.glsl.

const int casePart = 0;  // must match planter.frag and raster_renderer.cpp
const int soilPart = 1;
const int grassPart = 2;

uniform int planterPart;
uniform sampler2D soilColors;  // see planter_soil.frag
uniform int soilPieces;  // along each edge
uniform mat4 view;
uniform mat4 projection;
uniform vec4 eye;
vec3 eyePlace;  // the same in flat coordinates
uniform float pixelWidth;  // radians that one pixel covers

out vec3 place;   // in flat coordinates, like everything here
out vec3 facing;
out vec2 detail;  // for grass, how far up the blade we are, and a random number for it

const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));

// A cut through the edge of the case, from the soil over the rim and down to the floor: how far outside of the soil, and
// how high. Then where each piece faces at both of its ends, in degrees: 0 is outwards and 90 is up.
const int caseSteps = 12;
const vec2 caseCut[13] = vec2[13](vec2(0.0, 0.24), vec2(0.0, 0.338), vec2(0.0035, 0.3465), vec2(0.012, 0.350), vec2(0.108, 0.350),
                                  vec2(0.1165, 0.3465), vec2(0.120, 0.338), vec2(0.120, 0.288), vec2(0.115, 0.283),
                                  vec2(0.098, 0.283), vec2(0.098, 0.055), vec2(0.060, 0.055), vec2(0.060, 0.0));
const vec2 caseFacing[12] = vec2[12](vec2(180.0), vec2(180.0, 135.0), vec2(135.0, 90.0), vec2(90.0), vec2(90.0, 45.0), vec2(45.0, 0.0),
                                     vec2(0.0), vec2(0.0, -90.0), vec2(-90.0), vec2(0.0), vec2(-90.0), vec2(0.0));
const int cornerSteps = 6;
const float innerCorner = 0.04;

void makeCase()
{
    vec2 corner = corners[gl_VertexID % 6];
    int piece = gl_VertexID / 6;
    int around = (piece / caseSteps + int(corner.x)) % (4 * (cornerSteps + 1));
    int cut = piece % caseSteps;

    // Around a corner, and then straight on to the next one.
    int quarter = around / (cornerSteps + 1);
    float angle = 1.5707963 * (float(quarter) + float(around % (cornerSteps + 1)) / float(cornerSteps));
    vec2 way = vec2(cos(angle), sin(angle));
    vec2 middle = (planterSize - innerCorner) * vec2(quarter == 0 || quarter == 3 ? 1.0 : -1.0, quarter < 2 ? 1.0 : -1.0);
    vec2 edge = caseCut[cut + int(corner.y)];
    vec2 foot = middle + (innerCorner + edge.x) * way;
    place = vec3(foot.x, edge.y, foot.y);
    float turn = radians(corner.y > 0.5 ? caseFacing[cut].y : caseFacing[cut].x);
    facing = vec3(cos(turn) * way.x, sin(turn), cos(turn) * way.y);
}

float soilAt(vec2 foot)
{
    return mix(lowestSoil, highestSoil, textureLod(soilColors, 0.5 * foot / soilReach + 0.5, 1.0).a);
}

void makeSoil()
{
    int piece = gl_VertexID / 6;
    vec2 corner = (vec2(piece % soilPieces, piece / soilPieces) + corners[gl_VertexID % 6]) / float(soilPieces);
    vec2 foot = soilReach * (2.0 * corner - 1.0);
    place = vec3(foot.x, soilAt(foot), foot.y);
    facing = vec3(0.0, 1.0, 0.0);
}

// Each blade is a strip of three pieces and a tip, which bends over.
void makeGrass()
{
    const int perBlade = 21;
    const int perTuft = 16;
    int blade = gl_VertexID / perBlade;
    int corner = gl_VertexID % perBlade;
    vec2 tuft = vec2(float(blade / perTuft % 89), float(blade / perTuft / 89) + 100.0);
    vec2 middle = (planterSize - 0.05) * (2.0 * vec2(planterRandom(tuft), planterRandom(tuft + 31.0)) - 1.0);
    vec2 seed = vec2(float(blade % 127), float(blade / 127) + 300.0);
    float one = planterRandom(seed);
    float two = planterRandom(seed + 13.0);
    float three = planterRandom(seed + 71.0);

    float share = grassShare(middle);
    float angle = 6.2831853 * one;
    vec2 out2 = vec2(cos(angle), sin(angle));
    float away = sqrt(two);
    vec2 foot = clamp(middle + 0.075 * away * out2, vec2(0.02 - planterSize), vec2(planterSize - 0.02));
    float size = (0.045 + 0.095 * three) * (0.55 + 0.75 * planterRandom(tuft + 63.0)) * (0.5 + 0.5 * share);
    if (planterRandom(tuft + 7.0) > share)
    {
        size = 0.0;  // nothing grows here
    }

    int level = corner / 6;  // and 3 is the tip
    vec2 at = level < 3 ? corners[corner % 6] : vec2[3](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(0.5, 1.0))[corner - 18];
    float up = (float(level) + at.y) / 4.0;
    float lean = 0.25 + 0.75 * away * (0.4 + 0.6 * three);
    float turn = angle + 2.0 * (two - 0.5);
    vec2 over = vec2(cos(turn), sin(turn));
    vec3 middleLine = vec3(foot.x, soilAt(foot) - 0.004, foot.y) + size * vec3(0.75 * lean * up * up * over.x, up * (1.0 - 0.35 * lean * up), 0.75 * lean * up * up * over.y);
    vec3 along = normalize(vec3(1.5 * lean * up * over.x, 1.0 - 0.7 * lean * up, 1.5 * lean * up * over.y));
    vec3 side = vec3(-over.y, 0.0, over.x);

    // Never much thinner than a pixel, or it would flicker.
    float wide = max(0.0022 + 0.0020 * one, 0.45 * pixelWidth * distance(eyePlace, middleLine)) * (1.0 - 0.75 * up * up);
    wide = size > 0.0 ? wide : 0.0;
    place = middleLine + (2.0 * at.x - 1.0) * wide * side;
    facing = normalize(cross(side, along) + 0.45 * (2.0 * at.x - 1.0) * side);  // as if it was round
    detail = vec2(up, fract(one + 3.0 * planterRandom(tuft + 5.0)));
}

void main()
{
    eyePlace = intoFlat(eye);
    detail = vec2(0.0);
    if (planterPart == casePart)
    {
        makeCase();
    }
    else if (planterPart == soilPart)
    {
        makeSoil();
    }
    else
    {
        makeGrass();
    }
    gl_Position = projection * (bentRadius > 0.0 ? bend(place) : view * intoSpace(place));
}
