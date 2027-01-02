// A door with two leaves of gray metal that slide into the wall, a little deeper than the wall itself. The same
// as in lab.glsl, which has its own because it is only painted on there.

const vec2 doorSize = vec2(1.15, 2.90);  // half its width, and its height; must match lab.glsl and corridor.cpp

// How deep the leaves are in the wall, for an eye at this distance from it. They come closer as we do: once we are in the door it
// has no depth, and then the view from both rooms is the same. Must match door_place.cpp.
float doorDepth(float distance)
{
    return 0.16 * smoothstep(0.0, 1.2, distance);
}

// 1 on a line "wide" to each side of zero, softened over a pixel.
float doorLine(float away, float wide, float pixel)
{
    return (1.0 - smoothstep(max(wide - pixel, 0.0), wide + pixel, abs(away))) * min(1.0, 2.0 * wide / pixel);
}

float doorPlate(vec2 away, vec2 size, float pixel)
{
    vec2 inside = smoothstep(-pixel, pixel, size - abs(away));
    return inside.x * inside.y;
}

// "place" is along the wall from the middle of the door, and up from the floor. "way" is how far the line of sight moves
// there for each unit that it goes into the wall. "depth" is that of the leaves. "open" goes from 0 to 1. "beyond" becomes how much we see of the next room,
// which has been drawn already.
void addSlidingDoor(vec2 place, vec2 way, float depth, float open, float pixel, inout vec3 color, inout float beyond)
{
    vec2 middle = place - vec2(0.0, 0.5 * doorSize.y);
    vec2 size = vec2(doorSize.x, 0.5 * doorSize.y);
    float frame = doorPlate(middle - vec2(0.0, 0.06), size + vec2(0.17, 0.11), pixel);
    color *= 1.0 - 0.45 * exp(-16.0 * length(max(abs(middle - vec2(0.0, 0.06)) - size - vec2(0.17, 0.11), 0.0)));
    color = mix(color, vec3(0.13, 0.14, 0.15), frame);
    float hole = doorPlate(middle, size, pixel);
    if (hole <= 0.0)
    {
        return;
    }

    vec2 deep = place + way * depth;
    vec3 inside = vec3(0.055, 0.060, 0.065);  // the sides of the hole
    if (abs(deep.x) < doorSize.x && deep.y < doorSize.y)
    {
        float slid = abs(deep.x) - open * (doorSize.x - 0.04);
        float leaf = open > 0.0 ? smoothstep(-pixel, pixel, slid) : 1.0;
        beyond = hole * (1.0 - leaf);
        vec3 metal = vec3(0.235, 0.250, 0.265);
        metal *= 1.0 - 0.8 * doorLine(slid, 0.010, pixel);
        metal *= 1.0 - 0.4 * doorLine(deep.y - 0.75, 0.010, pixel) - 0.4 * doorLine(deep.y - 2.35, 0.010, pixel);
        metal *= 1.0 - 0.5 * exp(-10.0 * (doorSize.x - abs(deep.x))) - 0.5 * exp(-10.0 * (doorSize.y - deep.y));
        inside = deep.y > 0.0 ? metal : inside;  // below it is the floor before the leaves
    }
    color = mix(color, inside, hole);
}
