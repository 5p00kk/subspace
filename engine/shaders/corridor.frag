// The corridor between the labs: a long box that is looked at from inside, one ray for each pixel. Joined after look.glsl,
// curtain_light.glsl and sliding_door.glsl.

uniform mat4 worldFromCamera;
uniform vec2 tanHalf;      // of the view, across and up
uniform float pixelAngle;  // radians that one pixel covers
uniform vec2 doorsOpen;    // from 0 to 1, in the order of the doors
uniform vec2 switchPlace;  // the wall, as -1 or 1 along x, and where along z
uniform float switchGlow;  // from 0 to 1

in vec2 screen;
out vec4 outColor;

// Units. These must match corridor.cpp.
const vec3 corridorHalf = vec3(1.8, 1.9, 15.0);
const float doorAlong[2] = float[2](4.0, -4.0);
const float doorSide[2] = float[2](-1.0, 1.0);

const vec3 lampColor = vec3(0.80, 0.90, 1.0);
const vec2 lampHalf = vec2(0.16, 0.75);
const float lampsApart = 6.0;

// The letters of the signs are as bright as those on the computers behind the doors.
const vec3 signColor[2] = vec3[2](vec3(0.10, 1.0, 0.28), vec3(1.0, 0.43, 0.06));
const vec2 signHalf = vec2(0.66, 0.145);
const float signHeight = 3.28;  // of its middle
const float switchHeight = 1.35;

// L - S Y T E M P H A R U, seven rows of five dots each, from the top.
const int letters[84] = int[84](
    16, 16, 16, 16, 16, 16, 31,
    0, 0, 0, 31, 0, 0, 0,
    15, 16, 16, 14, 1, 1, 30,
    17, 17, 10, 4, 4, 4, 4,
    31, 4, 4, 4, 4, 4, 4,
    31, 16, 16, 30, 16, 16, 31,
    17, 27, 21, 21, 17, 17, 17,
    30, 17, 17, 30, 16, 16, 16,
    17, 17, 17, 31, 17, 17, 17,
    14, 17, 17, 31, 17, 17, 17,
    30, 17, 17, 30, 20, 18, 17,
    17, 17, 17, 17, 17, 17, 14);
const int words[18] = int[18](0, 1, 2, 3, 2, 4, 5, 6, 2,  // L-SYSTEMS
                              7, 8, 3, 2, 9, 10, 11, 6, -1);  // PHYSARUM
const int wordLength[2] = int[2](9, 8);

bool dotIsOn(int number, ivec2 at)
{
    int letter = at.x / 6;
    if (at.x < 0 || at.y < 0 || at.y > 6 || letter >= wordLength[number] || at.x % 6 == 5)
    {
        return false;
    }
    return ((letters[7 * words[9 * number + letter] + at.y] >> (4 - at.x % 6)) & 1) == 1;
}

// A sign made of small round lamps. "place" is from its middle, to the right and up.
vec3 signAt(int number, vec2 place, float pixel)
{
    const float apart = 0.0225;
    vec2 at = vec2(place.x, -place.y) / apart + 0.5 * vec2(float(6 * wordLength[number] - 1), 7.0);
    ivec2 cell = ivec2(floor(at));
    float away = length(at - floor(at) - 0.5) * apart;
    float soft = pixel / apart;
    float lamp = mix(1.0 - smoothstep(0.0085 - pixel, 0.0085 + pixel, away), 0.45, smoothstep(0.35, 0.9, soft));

    // Lamps nearby light up the dark plate a little.
    float near = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            near += dotIsOn(number, cell + ivec2(x, y)) ? 1.0 / 9.0 : 0.0;
        }
    }
    float on = dotIsOn(number, cell) ? lamp : 0.0;
    return vec3(0.006) + signColor[number] * (2.6 * on + 0.10 * near) + 0.006 * lamp;
}

float lampPower(float z)
{
    // The last one will not live much longer.
    if (z > -11.0)
    {
        return 1.0;
    }
    float hum = softNoise(vec2(lookTime * 7.0, 3.0));
    float fail = step(0.72, softNoise(vec2(lookTime * 0.45, 8.0))) * step(0.45, softNoise(vec2(lookTime * 15.0, 1.0)));
    return (0.55 + 0.15 * hum) * (1.0 - 0.9 * fail);
}

vec3 lightAt(vec3 place, vec3 normal)
{
    vec3 sum = vec3(0.0);
    for (int i = -2; i <= 2; ++i)
    {
        vec3 lamp = vec3(0.0, 2.0 * corridorHalf.y + 0.05, lampsApart * float(i));
        vec3 way = lamp - place;
        float square = dot(way, way) + 0.25;
        way /= sqrt(square);
        sum += lampColor * lampPower(lamp.z) * (0.03 + max(dot(normal, way), 0.0)) * max(way.y, 0.06) / square;
    }
    for (int i = 0; i < 2; ++i)
    {
        vec3 way = vec3(doorSide[i] * (corridorHalf.x - 0.7), signHeight - 0.05, doorAlong[i]) - place;
        float square = dot(way, way) + 0.10;
        sum += 0.10 * signColor[i] * (0.15 + max(dot(normal, way) / sqrt(square), 0.0)) / square;
    }
    return 1.05 * sum + vec3(0.016, 0.019, 0.022);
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

// The ray from "from" hits the closest sign that hangs across the corridor, or the walls. "travelled" is how far it has come
// already. Returns what is there, and for the floor also how much it mirrors. "still" is what shines without power.
vec3 look(vec3 from, vec3 direction, float travelled, out vec3 hit, out vec3 normal, out float gloss, out vec3 still)
{
    gloss = 0.0;
    still = vec3(0.0);
    vec3 middle = vec3(0.0, corridorHalf.y, 0.0);
    vec3 way = mix(direction, vec3(1e-6), lessThan(abs(direction), vec3(1e-6)));
    vec3 far3 = (sign(way) * corridorHalf - (from - middle)) / way;
    float far = max(min(far3.x, min(far3.y, far3.z)), 0.0);

    // Each sign sticks out from the wall beside its door, towards where we start, and can be read from both sides.
    int found = -1;
    for (int i = 0; i < 2; ++i)
    {
        float z = doorAlong[i] + 1.50;
        float t = (z - from.z) / way.z;
        vec2 at = (from + t * way).xy - vec2(doorSide[i] * (corridorHalf.x - 0.05 - signHalf.x), signHeight);
        if (t > 0.0 && t < far && abs(at.x) < signHalf.x && abs(at.y) < signHalf.y)
        {
            far = t;
            found = i;
        }
    }
    hit = from + far * direction;
    float reach = travelled + far;
    if (found >= 0)
    {
        normal = vec3(0.0, 0.0, -sign(direction.z));
        vec2 at = hit.xy - vec2(doorSide[found] * (corridorHalf.x - 0.05 - signHalf.x), signHeight);
        float pixel = max(pixelAngle * reach / max(abs(direction.z), 0.1), 1e-4);
        float rim = max(abs(at.x) - signHalf.x, abs(at.y) - signHalf.y) + 0.012;
        return mix(signAt(found, vec2(at.x * normal.z, at.y), pixel), vec3(0.03), smoothstep(-pixel, pixel, rim));
    }

    vec3 side = step(far3, far3.yzx) * step(far3, far3.zxy);
    normal = -normalize(side * sign(way));
    float pixel = max(pixelAngle * reach / max(abs(dot(normal, direction)), 0.10), 1e-4);
    vec3 glow = vec3(0.0);
    vec3 paint;
    if (normal.y > 0.5)
    {
        // Dark tiles, polished by many feet.
        vec2 toGap = abs(hit.xz - 0.9 * round(hit.xz / 0.9));
        float gap = max(doorLine(toGap.x, 0.005, pixel), doorLine(toGap.y, 0.005, pixel));
        float worn = softNoise(hit.xz * 1.3) * 0.5 + softNoise(hit.xz * 5.0) * 0.5;
        paint = vec3(0.105, 0.115, 0.115) * (0.85 + 0.3 * worn) * (1.0 - 0.7 * gap);
        gloss = (0.75 + 0.25 * worn) * (1.0 - 0.9 * gap);
    }
    else if (normal.y < -0.5)
    {
        float nearest = clamp(round(hit.z / lampsApart), -2.0, 2.0) * lampsApart;
        vec2 at = vec2(hit.x, hit.z - nearest);
        float gap = max(doorLine(hit.z - 1.5 * round(hit.z / 1.5), 0.006, pixel), doorLine(abs(hit.x) - 0.6, 0.006, pixel));
        paint = vec3(0.34, 0.35, 0.35) * (1.0 - 0.6 * gap);
        paint = mix(paint, vec3(0.05), doorPlate(at, lampHalf + 0.05, pixel));
        glow = 4.5 * (1.0 - 0.93 * outage) * lampColor * lampPower(nearest) * doorPlate(at, lampHalf, pixel);
    }
    else
    {
        // Pale panels above, and a dark green strip below, as in an old hospital.
        bool alongIt = abs(normal.x) > 0.5;
        float along = alongIt ? hit.z : hit.x;
        float gap = doorLine(along - 1.5 * round(along / 1.5), 0.006, pixel);
        float low = smoothstep(-pixel, pixel, 1.15 - hit.y);
        float dirt = softNoise(vec2(along * 2.0, hit.y * 3.0)) * 0.5 + softNoise(vec2(along * 9.0, hit.y * 7.0)) * 0.5;
        paint = mix(vec3(0.46, 0.48, 0.46), vec3(0.085, 0.135, 0.120), low) * (0.88 + 0.18 * dirt);
        paint *= 1.0 - 0.6 * gap;
        paint = mix(paint, vec3(0.035), doorLine(hit.y - 1.15, 0.014, pixel));
        paint = mix(paint, vec3(0.040), smoothstep(-pixel, pixel, 0.16 - hit.y));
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
                    addSlidingDoor(vec2(hit.z - doorAlong[i], hit.y), into, doorsOpen[i], pixel, paint);
                }
            }
        }
    }

    // Corners are darker.
    vec3 room = corridorHalf - abs(hit - middle);
    vec3 near = (1.0 - abs(normal)) * 0.5 * exp(-3.5 * max(room, 0.0));
    float open = (1.0 - near.x) * (1.0 - near.y) * (1.0 - near.z);
    vec3 color = paint * lightAt(hit, normal) * open + glow + still * (1.0 - outage);
    still = still * outage + min(paint, 1.0) * curtainGlow(hit, normal) * open;
    return color;
}

void main()
{
    vec3 direction = normalize(mat3(worldFromCamera) * vec3((2.0 * screen - 1.0) * tanHalf, -1.0));
    vec3 hit;
    vec3 normal;
    float gloss;
    vec3 color = look(worldFromCamera[3].xyz, direction, 0.0, hit, normal, gloss, stillShines);
    if (gloss > 0.0)
    {
        // The floor is not quite even, so what it shows wavers a little.
        vec2 uneven = vec2(softNoise(hit.xz * 3.0), softNoise(hit.xz * 3.0 + 9.0)) - 0.5;
        vec3 up = normalize(vec3(0.012 * uneven.x, 1.0, 0.012 * uneven.y));
        float share = gloss * (0.06 + 0.70 * pow(1.0 - max(-direction.y, 0.0), 4.0));
        float far = length(hit - worldFromCamera[3].xyz);
        vec3 nextHit;
        vec3 nextNormal;
        float nextGloss;
        vec3 nextStill;
        vec3 mirrored = look(hit + vec3(0.0, 1e-3, 0.0), reflect(direction, up), 2.5 * far + 1.0, nextHit, nextNormal, nextGloss, nextStill);
        color = mix(color, mirrored, share);
        if (curtainLight > 0.0 && nextHit.z < 0.05 - corridorHalf.z)
        {
            nextStill += curtainInFloor(nextHit - curtainPlace);
        }
        stillShines += share * nextStill;
    }
    outColor = vec4(toScreen(color), 1.0);
}
