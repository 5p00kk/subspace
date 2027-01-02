// The corridor between the labs: a long box that is looked at from inside, one ray for each pixel. Joined after look.glsl,
// curtain_light.glsl and sliding_door.glsl.

uniform mat4 worldFromCamera;
uniform vec2 tanHalf;      // of the view, across and up
uniform float pixelAngle;  // radians that one pixel covers
uniform vec2 doorsOpen;    // from 0 to 1, in the order of the doors
uniform vec2 switchPlace;  // the wall, as -1 or 1 along x, and where along z
uniform float switchGlow;  // from 0 to 1

// What the floor mirrors of the rooms behind the doors. Linear light.
const vec3 roomGlow[2] = vec3[2](vec3(0.60, 0.61, 0.62), vec3(0.05, 0.055, 0.06));

in vec2 screen;
out vec4 outColor;

// Units. These must match corridor.cpp.
const vec3 corridorHalf = vec3(1.8, 1.9, 15.0);
const float doorAlong[2] = float[2](4.0, -4.0);
const float doorSide[2] = float[2](-1.0, 1.0);

const vec3 lampColor = vec3(0.97, 1.0, 1.03);
const vec2 lampHalf = vec2(0.34, 1.05);
const float lampsApart = 3.0;
const float lastLamp = 4.0;  // they are numbered from minus this to this

const float switchHeight = 1.35;

// Beside each door, on the wall: a small plate of dark plastic. The letters are cut into it, down to a white layer.
const vec2 plateHalf = vec2(0.215, 0.105);
const float plateCorner = 0.010;
const float plateBevel = 0.005;
const float plateHeight = 1.62;  // of its middle
const float plateBeside = 1.62;  // from the middle of the door, towards where we start

// How far it is to the middle of a stroke. Strokes have straight ends, half as far beyond the last point as they are wide.
float toLine(vec2 place, vec2 from, vec2 to)
{
    vec2 along = normalize(to - from);
    place -= from;
    float way = dot(place, along);
    return max(abs(dot(place, vec2(-along.y, along.x))), max(-way, way - length(to - from)));
}

// A part of a circle. It reaches "half" to both sides of where "toward" points, both in radians.
float toArc(vec2 place, vec2 middle, float radius, float toward, float halfAngle)
{
    vec2 way = vec2(cos(toward), sin(toward));
    place -= middle;
    place = vec2(dot(place, way), abs(dot(place, vec2(-way.y, way.x))));
    vec2 end = vec2(cos(halfAngle), sin(halfAngle));
    float beyond = dot(place, vec2(-end.y, end.x));
    return beyond > 0.0 ? max(abs(dot(place, end) - radius), beyond) : abs(length(place) - radius);
}

// The letters that the plates need: L A B P N T S M O D 1 2. They are one unit high, and all equally wide, as on a typewriter.
const float letterWidth = 0.50;
const float letterStep = 0.76;  // from one to the next

// How far it is to the middle of a stroke.
float toLetter(int letter, vec2 p)
{
    const float quarter = 1.5707963;
    const float w = letterWidth;
    float left = toLine(p, vec2(0.0), vec2(0.0, 1.0));
    switch (letter)
    {
    case 0:
        return min(left, toLine(p, vec2(0.0), vec2(w, 0.0)));
    case 1:
        return min(toLine(vec2(abs(p.x - 0.5 * w), p.y), vec2(0.0, 1.0), vec2(0.5 * w, 0.0)), toLine(p, vec2(0.20 * w, 0.27), vec2(0.80 * w, 0.27)));
    case 2:
    {
        float lines = min(toLine(p, vec2(0.0), vec2(w - 0.26, 0.0)), toLine(p, vec2(0.0, 0.52), vec2(w - 0.26, 0.52)));
        lines = min(lines, toLine(p, vec2(0.0, 1.0), vec2(w - 0.28, 1.0)));
        return min(min(left, lines), min(toArc(p, vec2(w - 0.26, 0.26), 0.26, 0.0, quarter), toArc(p, vec2(w - 0.28, 0.76), 0.24, 0.0, quarter)));
    }
    case 3:
    {
        float lines = min(toLine(p, vec2(0.0, 0.46), vec2(w - 0.27, 0.46)), toLine(p, vec2(0.0, 1.0), vec2(w - 0.27, 1.0)));
        return min(min(left, lines), toArc(p, vec2(w - 0.27, 0.73), 0.27, 0.0, quarter));
    }
    case 4:
        return min(min(left, toLine(p, vec2(w, 0.0), vec2(w, 1.0))), toLine(p, vec2(0.0, 1.0), vec2(w, 0.0)));
    case 5:
        return min(toLine(p, vec2(0.0, 1.0), vec2(w, 1.0)), toLine(p, vec2(0.5 * w, 0.0), vec2(0.5 * w, 1.0)));
    case 6:
        return min(toArc(p, vec2(0.25, 0.75), 0.25, 1.75 * quarter, 1.35 * quarter), toArc(p, vec2(0.25, 0.25), 0.25, -0.25 * quarter, 1.35 * quarter));
    case 7:
    {
        vec2 side = vec2(abs(p.x - 0.5 * w), p.y);
        return min(toLine(side, vec2(0.5 * w, 0.0), vec2(0.5 * w, 1.0)), toLine(side, vec2(0.5 * w, 1.0), vec2(0.0, 0.42)));
    }
    case 8:
    {
        float r = 0.5 * w;
        float sides = toLine(vec2(abs(p.x - r), p.y), vec2(r, r), vec2(r, 1.0 - r));
        return min(sides, min(toArc(p, vec2(r), r, -quarter, quarter), toArc(p, vec2(r, 1.0 - r), r, quarter, quarter)));
    }
    case 9:
    {
        float r = 0.27;
        vec2 half2 = vec2(p.x, abs(p.y - 0.5));
        float lines = min(toLine(half2, vec2(0.0, 0.5), vec2(w - r, 0.5)), toLine(half2, vec2(w, 0.0), vec2(w, 0.5 - r)));
        return min(min(left, lines), toArc(half2, vec2(w - r, 0.5 - r), r, 0.5 * quarter, 0.5 * quarter));
    }
    case 10:
        p.x -= 0.5 * w;
        return min(min(toLine(p, vec2(0.0), vec2(0.0, 1.0)), toLine(p, vec2(0.0, 1.0), vec2(-0.21, 0.80))), toLine(p, vec2(-0.21, 0.0), vec2(0.21, 0.0)));
    default:
        return min(min(toArc(p, vec2(0.25, 0.75), 0.25, 0.65 * quarter, 1.25 * quarter), toLine(p, vec2(0.452, 0.603), vec2(0.0, 0.0))), toLine(p, vec2(0.0), vec2(w, 0.0)));
    }
}

// LAB 1 PLANTS and LAB 2 MOLDS, with -1 for no letter.
const int words[22] = int[22](0, 1, 2, -1, 10, 3, 0, 1, 4, 5, 6,
                              0, 1, 2, -1, 11, 7, 8, 0, 9, 6, -1);

// 1 where there is ink. The writing begins at zero, and its letters are "high". "pixel" is in units.
float writing(int from, int count, vec2 place, float high, float stroke, float pixel)
{
    vec2 p = place / high;
    float away = 1e3;
    for (int i = 0; i < count; ++i)
    {
        int letter = words[from + i];
        if (letter >= 0)
        {
            away = min(away, max(toLetter(letter, p), abs(p.y - 0.5) - 0.5));  // slanted ends are cut off level
        }
        p.x -= letterStep;
    }
    return doorLine(high * away, high * stroke, pixel);
}

// 1 in the letters. "place" is from the middle of the plate, to the right and up.
float engraving(int number, vec2 place, float pixel)
{
    vec2 start = place + vec2(plateHalf.x - 0.040, 0.0);
    float ink = writing(11 * number, 5, start - vec2(0.0, 0.004), 0.058, 0.066, pixel);
    return max(ink, writing(11 * number + 5, 6, start + vec2(0.0, 0.056), 0.030, 0.062, pixel));
}

// Below 0 inside the plate.
float toPlateEdge(vec2 place)
{
    vec2 beyond = abs(place) - plateHalf + plateCorner;
    return length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - plateCorner;
}

// "way" is the line of sight, to the right, up and out of the wall, and "hit" is the place in the corridor.
void addPlate(int number, vec2 place, vec3 way, vec3 hit, float pixel, inout vec3 color, inout vec3 glow)
{
    float edge = toPlateEdge(place);

    // It is a little thick, so it has a shadow, and a soft one around it.
    color *= 1.0 - 0.45 * exp(-130.0 * max(toPlateEdge(place + vec2(0.0, 0.005)), 0.0)) - 0.12 * exp(-28.0 * max(edge, 0.0));
    float plate = 1.0 - smoothstep(-pixel, pixel, edge);
    if (plate <= 0.0)
    {
        return;
    }

    // Which way the surface leans, to the right and up: outwards at the edge, and a little everywhere, as plastic is never quite flat.
    vec2 away = vec2(toPlateEdge(place + vec2(1e-3, 0.0)), toPlateEdge(place + vec2(0.0, 1e-3))) - edge;
    vec2 lean = 0.75 * away * 1e3 * smoothstep(-plateBevel - pixel, -plateBevel + pixel, edge);
    lean += 0.010 * (vec2(softNoise(place * 16.0 + 3.0), softNoise(place * 16.0 + 41.0)) - 0.5);
    float grain = mix(softNoise(place * 1500.0), 0.5, smoothstep(0.0004, 0.0015, pixel));
    vec3 paint = vec3(0.050, 0.054, 0.060) * (0.85 + 0.30 * grain);

    // The cut is not deep. Its upper edge has a shadow, and the lower one catches the light.
    float ink = engraving(number, place, pixel);
    float deep = 0.0011;
    float above = engraving(number, place + vec2(0.0, deep), pixel);
    paint = mix(paint, vec3(0.74, 0.74, 0.72) * (1.0 - 0.45 * (1.0 - above)), ink);
    paint += 0.10 * (1.0 - ink) * above;
    float gloss = 1.0 - 0.85 * ink;

    // Two small steel screws with a slot.
    vec2 screw = vec2(abs(place.x) - plateHalf.x + 0.016, place.y);
    float fromScrew = length(screw);
    paint *= 1.0 - 0.6 * (1.0 - smoothstep(0.0062, 0.0085 + pixel, fromScrew));
    float head = 1.0 - smoothstep(0.0062 - pixel, 0.0062 + pixel, fromScrew);
    float turned = place.x > 0.0 ? 0.5 : 1.9;
    float slot = doorLine(dot(screw, vec2(cos(turned), sin(turned))), 0.0009, pixel);
    paint = mix(paint, vec3(0.42, 0.43, 0.44) * (1.0 + 30.0 * screw.y) * (1.0 - 0.8 * slot), head);
    lean = mix(lean, 40.0 * screw, head);

    // The lamps in the ceiling shine on it, blurred because it is satin. Below them it mirrors the white room.
    vec3 facing = normalize(vec3(lean, 1.0));
    vec3 mirrored = reflect(way, facing);
    float up = (2.0 * corridorHalf.y - hit.y) / max(mirrored.y, 1e-3);
    float across = corridorHalf.x - up * mirrored.z;  // from the middle of the corridor
    float lamp = mirrored.y > 0.02 ? 1.0 - smoothstep(0.0, 0.75, abs(across) - 0.15) : 0.0;
    float share = 0.04 + 0.60 * pow(1.0 - clamp(-dot(way, facing), 0.0, 1.0), 5.0);
    vec3 shine = lampColor * (0.55 + 2.6 * lamp) * share * gloss * (1.0 - 0.95 * outage);

    color = mix(color, paint * clamp(1.0 + 0.9 * lean.y, 0.2, 2.0), plate);
    glow += plate * shine;
}

vec3 lightAt(vec3 place, vec3 normal)
{
    float direct = 0.0;
    for (float i = -lastLamp; i <= lastLamp; ++i)
    {
        vec3 way = vec3(0.0, 2.0 * corridorHalf.y + 0.1, lampsApart * i) - place;
        float square = dot(way, way) + 0.8;
        direct += max(dot(normal, way), 0.0) * max(way.y, 0.0) / (square * square);
    }

    // White walls scatter light everywhere. Without power the dark should be as deep as with darker ones.
    return lampColor * (3.6 * direct + 0.50) * (1.0 - 0.75 * outage);
}

// The light switch. "place" is from its middle.
void addSwitch(vec2 place, float pixel, inout vec3 color, inout vec3 glow)
{
    if (max(abs(place.x), abs(place.y)) > 0.3)
    {
        return;
    }
    const vec2 size = vec2(0.070, 0.105);  // half its width and height
    color *= 1.0 - 0.40 * exp(-32.0 * length(max(abs(place + vec2(0.0, 0.012)) - size, 0.0)));
    color = mix(color, vec3(0.70, 0.70, 0.67), doorPlate(place, size, pixel));

    // The rocker leans out at the top, and catches the light there.
    const vec2 rocker = vec2(0.032, 0.056);
    color = mix(color, vec3(0.80, 0.80, 0.77) * mix(0.62, 1.08, smoothstep(-0.006, 0.006, place.y)), doorPlate(place, rocker, pixel));
    vec2 toSide = abs(place) - rocker;
    color *= 1.0 - 0.65 * doorLine(max(toSide.x, toSide.y), 0.004, pixel);

    // A tiny lamp that hardly shines: the switch is a secret. It is on even without power.
    float away = length(place - vec2(0.0, -0.082));
    float lamp = 1.0 - smoothstep(0.007 - pixel, 0.007 + pixel, away);
    color = mix(color, vec3(0.45, 0.16, 0.03), lamp);
    glow += vec3(1.1, 0.45, 0.06) * (0.035 + 0.45 * switchGlow) * (2.0 * lamp + exp(-34.0 * away));
}

// Where the ray from "from" hits the walls. "travelled" is how far it has come
// already. Returns what is there, and for the floor also how much it mirrors. "still" is what shines without power, and
// "beyond" how much we see of the room behind a door.
vec3 look(vec3 from, vec3 direction, float travelled, out vec3 hit, out vec3 normal, out float gloss, out vec3 still, out float beyond)
{
    gloss = 0.0;
    beyond = 0.0;
    still = vec3(0.0);
    vec3 middle = vec3(0.0, corridorHalf.y, 0.0);
    vec3 way = mix(direction, vec3(1e-6), lessThan(abs(direction), vec3(1e-6)));
    vec3 far3 = (sign(way) * corridorHalf - (from - middle)) / way;
    float far = max(min(far3.x, min(far3.y, far3.z)), 0.0);

    hit = from + far * direction;
    float reach = travelled + far;
    vec3 side = step(far3, far3.yzx) * step(far3, far3.zxy);
    normal = -normalize(side * sign(way));
    float pixel = max(pixelAngle * reach / max(abs(dot(normal, direction)), 0.10), 1e-4);
    vec3 glow = vec3(0.0);
    vec3 paint;
    if (normal.y > 0.5)
    {
        // Polished tiles with tiny specks, as in the lab of the plants.
        vec2 tile = round(hit.xz / 1.2 - 0.5);
        vec2 toGap = hit.xz - 1.2 * round(hit.xz / 1.2);
        float gap = max(doorLine(toGap.x, 0.005, pixel), doorLine(toGap.y, 0.005, pixel));
        float specks = 0.5 * softNoise(hit.xz * 130.0) + 0.5 * softNoise(hit.xz * 351.0 + 5.0);
        paint = vec3(0.50, 0.515, 0.53) * mix(0.90 + 0.20 * specks, 1.0, smoothstep(0.004, 0.03, pixel));
        paint *= (0.975 + 0.05 * randomIn(tile + 40.0)) * (1.0 - 0.45 * gap);
        gloss = 1.0 - 0.6 * gap;
    }
    else if (normal.y < -0.5)
    {
        float nearest = clamp(round(hit.z / lampsApart), -lastLamp, lastLamp) * lampsApart;
        vec2 at = vec2(hit.x, hit.z - nearest);
        float across = hit.z - 1.5 - lampsApart * round((hit.z - 1.5) / lampsApart);
        float gap = max(doorLine(across, 0.006, pixel), doorLine(abs(hit.x) - 0.6, 0.006, pixel));
        paint = vec3(0.74, 0.75, 0.76) * (1.0 - 0.5 * gap);

        // The lamps: bright panes behind a fine grid.
        paint = mix(paint, vec3(0.30), doorPlate(at, lampHalf + 0.05, pixel));
        vec2 toBar = at - 0.14 * round(at / 0.14);
        float bars = max(doorLine(toBar.x, 0.005, pixel), doorLine(toBar.y, 0.005, pixel));
        glow = vec3(4.6, 4.85, 5.1) * (1.0 - 0.93 * outage) * doorPlate(at, lampHalf, pixel) * (1.0 - 0.4 * bars);
    }
    else
    {
        // White panels with thin gaps, and a gray skirting board.
        bool alongIt = abs(normal.x) > 0.5;
        float along = alongIt ? hit.z : hit.x;
        float panel = round(along / 1.5 - 0.5) + 7.0 * normal.x + 30.0;
        float gap = max(doorLine(along - 1.5 * round(along / 1.5), 0.005, pixel), doorLine(hit.y - 2.30, 0.005, pixel));
        paint = vec3(0.80, 0.81, 0.82) * (0.975 + 0.05 * randomIn(vec2(panel, step(2.30, hit.y))));
        paint *= 1.0 - 0.60 * gap;
        paint = mix(paint, vec3(0.30, 0.31, 0.32), smoothstep(-pixel, pixel, 0.16 - hit.y));
        if (alongIt)
        {
            if (normal.x * switchPlace.x < 0.0)
            {
                addSwitch(vec2(hit.z - switchPlace.y, hit.y - switchHeight), pixel, paint, still);
            }
            for (int i = 0; i < 2; ++i)
            {
                if (normal.x * doorSide[i] < 0.0 && abs(hit.z - doorAlong[i]) < 1.6)
                {
                    vec2 into = vec2(direction.z, direction.y) / max(abs(direction.x), 1e-3);
                    addSlidingDoor(vec2(hit.z - doorAlong[i], hit.y), into, doorDepth(corridorHalf.x - doorSide[i] * worldFromCamera[3].x), doorsOpen[i], pixel, paint, beyond);
                    glow += beyond * roomGlow[i];
                }
                vec2 onPlate = vec2(-normal.x * (hit.z - doorAlong[i] - plateBeside), hit.y - plateHeight);
                if (normal.x * doorSide[i] < 0.0 && max(abs(onPlate.x), abs(onPlate.y)) < 0.4)
                {
                    addPlate(i, onPlate, vec3(-normal.x * direction.z, direction.y, normal.x * direction.x), hit, pixel, paint, glow);
                }
            }
        }
    }

    if (beyond >= 1.0)
    {
        return glow;
    }

    // Corners are darker.
    vec3 room = corridorHalf - abs(hit - middle);
    vec3 near = (1.0 - abs(normal)) * 0.30 * exp(-2.5 * max(room, 0.0));
    float open = (1.0 - near.x) * (1.0 - near.y) * (1.0 - near.z);
    vec3 color = paint * (1.0 - beyond) * lightAt(hit, normal) * open + glow + still * (1.0 - outage);
    still = still * outage + 0.5 * paint * curtainGlow(hit, normal) * open;
    return color;
}

void main()
{
    vec3 direction = normalize(mat3(worldFromCamera) * vec3((2.0 * screen - 1.0) * tanHalf, -1.0));
    vec3 hit;
    vec3 normal;
    float gloss;
    float beyond;
    vec3 color = look(worldFromCamera[3].xyz, direction, 0.0, hit, normal, gloss, stillShines, beyond);
    if (beyond >= 1.0)
    {
        discard;
    }
    if (gloss > 0.0)
    {
        // The floor is not quite even, so what it shows wavers a little.
        vec2 uneven = vec2(softNoise(hit.xz * 3.0), softNoise(hit.xz * 3.0 + 9.0)) - 0.5;
        vec3 up = normalize(vec3(0.012 * uneven.x, 1.0, 0.012 * uneven.y));
        float share = gloss * (0.05 + 0.55 * pow(1.0 - max(-direction.y, 0.0), 4.0));
        float far = length(hit - worldFromCamera[3].xyz);
        vec3 nextHit;
        vec3 nextNormal;
        float nextGloss;
        vec3 nextStill;
        float nextBeyond;
        vec3 mirrored = look(hit + vec3(0.0, 1e-3, 0.0), reflect(direction, up), 2.5 * far + 1.0, nextHit, nextNormal, nextGloss, nextStill, nextBeyond);
        color = mix(color, mirrored, share);
        if (curtainLight > 0.0 && nextHit.z < 0.05 - corridorHalf.z)
        {
            nextStill += curtainInFloor(nextHit - curtainPlace);
        }
        stillShines += share * nextStill;
    }
    outColor = vec4(toScreen(color), 1.0 - beyond);
}
