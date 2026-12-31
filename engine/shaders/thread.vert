// A piece of a mold's thread: a flat ribbon that always faces the camera. The points of all
// threads are in one list, and each piece reads four in a row: the two it joins, and one on
// either side to know which way the thread bends. Points with a radius below 0 separate the
// threads. Vertices 6 to 17 are the round ends of a piece, where it points at the
// camera or away from it.

layout(location = 0) in vec4 before;  // position and radius
layout(location = 1) in vec4 from;
layout(location = 2) in vec4 to;
layout(location = 3) in vec4 after;
layout(location = 4) in vec2 fromMore;  // glow, and the way from the start of the thread
layout(location = 5) in vec2 toMore;

uniform mat4 model;
uniform mat4 modelView;
uniform mat4 projection;
uniform float scale;
uniform float yaw;
uniform float pixelSize;  // at distance 1
uniform bool solid;       // draw only threads thick enough to hide what is behind them, or the others

out float across;    // from -1 to 1 over the ribbon
out float beyond;    // from 0 to 1 over a round end
out float thread;    // the part of it that is thread, the rest is a soft edge
out float cover;     // below 1 if the thread is thinner than a pixel
out float glow;
out float way;       // from the start of the thread
out float wide;      // radius
out vec3 worldPlace;
out vec3 cameraPlace;

vec3 turned(vec3 v)
{
    float c = cos(yaw);
    float s = sin(yaw);
    return scale * vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

vec3 toCamera(vec3 v)
{
    return (modelView * vec4(turned(v), 1.0)).xyz;
}

void main()
{
    const vec2 corners[6] = vec2[6](vec2(0.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(0.0, -1.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);  // nowhere
    across = beyond = thread = cover = glow = way = wide = 0.0;
    worldPlace = cameraPlace = vec3(0.0);
    if (from.w < 0.0 || to.w < 0.0)
    {
        return;
    }
    float middlePixel = pixelSize * max(-toCamera(0.5 * (from.xyz + to.xyz)).z, 0.05);
    bool thick = fromMore.x >= 0.0 && toMore.x >= 0.0 && 0.5 * scale * (from.w + to.w) > 1.1 * middlePixel;
    if (thick != solid)
    {
        return;
    }
    vec2 corner = corners[gl_VertexID % 6];
    bool roundEnd = gl_VertexID >= 6;
    bool atEnd = roundEnd ? gl_VertexID >= 12 : corner.x > 0.5;
    vec4 here = atEnd ? to : from;
    vec3 place = toCamera(here.xyz);
    vec3 along = atEnd ? toCamera(after.xyz) - toCamera(from.xyz) : toCamera(to.xyz) - toCamera(before.xyz);
    if (roundEnd && abs(dot(along, place)) < 0.72 * length(along) * length(place))
    {
        return;  // seen from the side, pieces fit together without round ends
    }
    vec3 side = cross(along, place);
    side = length(side) > 1e-9 ? normalize(side) : vec3(1.0, 0.0, 0.0);

    float pixel = pixelSize * max(-place.z, 0.05);
    float radius = scale * here.w;
    float drawn = max(radius, 0.6 * pixel);
    cover = radius / drawn;
    float ribbon = drawn + 0.7 * pixel;
    thread = drawn / ribbon;
    way = atEnd ? toMore.y : fromMore.y;
    wide = here.w;
    across = corner.y;
    glow = atEnd ? toMore.x : fromMore.x;
    place += corner.y * ribbon * side;
    if (roundEnd && corner.x > 0.5)
    {
        // Outwards, and away from the camera like the back of a ball.
        vec3 toward = normalize(place);
        vec3 outwards = normalize(cross(toward, side));
        place += ribbon * ((dot(outwards, along) > 0.0) == atEnd ? outwards : -outwards) + ribbon * toward;
        beyond = 1.0;
    }
    cameraPlace = place;
    worldPlace = (model * vec4(turned(here.xyz), 1.0)).xyz;
    gl_Position = projection * vec4(place, 1.0);
}
