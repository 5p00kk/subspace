// The desk with the dish and the camera, see mold_desk.cpp. Joined after look.glsl, physarum_lab.glsl and physarum_light.glsl.

uniform vec3 eye;
uniform mat4 model;
uniform float lampPower;  // of the ring around the lens, from 0 to 1
uniform float recording;  // from 0 to 1, how brightly the red lamp shines
uniform int radioColumns[48];  // see PhysarumLab
uniform float radioLight;      // of its display, from 0 to 1
uniform float radioGlow;       // the same, for when someone looks at it

in vec3 local;
in vec3 worldPosition;
in vec3 normal;
in vec2 uv;  // u is the kind of surface, and v goes across the shadow of a cord

out vec4 outColor;

// These must match mold_desk.cpp.
const float deskTop = 0.90;
const vec3 dish = vec3(0.0, 0.938, 0.04);
const vec2 dishHalf = vec2(0.240, 0.150);
const vec3 ring = vec3(0.0, 1.322, 0.04);
const vec3 orange = vec3(0.88, 0.33, 0.030);  // redder than the case of the computer, which gets the rest from its screen
const vec3 radioHalf = vec3(0.140, 0.081, 0.047);
const vec3 radioPlace = vec3(0.87, 0.858, 0.20);
const float radioYaw = -0.30;
const float wideTop = 0.858;
const vec3 amber = vec3(1.0, 0.43, 0.06);
const vec3 jelly = vec3(0.115, 0.060, 0.020);
const vec3 ringColor = vec3(1.0, 0.94, 0.84);

// The mold fills the dish, just as the big screen shows it. It shines by itself as it does there, and the light of the room only falls on
// the jelly below.
vec3 moldInDish(vec2 place, vec3 light)
{
    vec2 at = 0.5 + 0.5 * vec2(place.x, -place.y) / dishHalf;
    vec2 wide = max(abs(dFdx(at)), abs(dFdy(at))) * vec2(textureSize(trail, 0));
    float amount = textureLod(trail, at, max(log2(max(wide.x, wide.y)) - 0.6, 0.0)).r;
    if (dot(abs(moldSome) + abs(moldMost), vec3(1.0)) < 1e-4)
    {
        return jelly * light;  // nothing grows yet
    }
    amount = pow(amount, 0.65);  // the dish is small, so faint threads need some help
    return max(1.6 * lampPower * moldColor(amount) + 0.20 * (1.0 - amount) * (1.0 - amount) * jelly * light, 0.0);
}

// How far it is to a rectangle.
float toRectangle(vec2 place, vec2 middle, vec2 halfSize)
{
    return length(max(abs(place - middle) - halfSize, 0.0));
}

// The ring around the lens lights up the dish and some of the desk.
vec3 ringLight(vec3 place, vec3 facing)
{
    vec3 way = ring - place;
    float square = dot(way, way);
    way /= sqrt(square);
    float beam = smoothstep(0.30, 0.95, way.y);
    return ringColor * lampPower * 0.20 * beam * max(dot(facing, way), 0.0) / (square + 0.01);
}

// The display of the radio, from its middle: small round lamps in 48 columns and 7 rows.
const vec2 displayMiddle = vec2(0.0, 0.034);
const vec2 displayHalf = vec2(0.120, 0.025);
vec3 radioDisplay(vec2 place)
{
    const float apart = 0.00475;
    vec2 wide = fwidth(place) / apart;
    float lit = 0.0;
    float near = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        vec2 at = vec2(place.x, -place.y) / apart + vec2(24.0, 3.5) + (vec2(i % 3, i / 3) - 1.0) / 3.0 * wide;
        ivec2 cell = ivec2(floor(at));
        if (cell.x >= 0 && cell.x < 48 && cell.y >= 0 && cell.y < 7 && ((radioColumns[cell.x] >> cell.y) & 1) == 1)
        {
            lit += (1.0 - smoothstep(0.30, 0.55, length(fract(at) - 0.5))) / 9.0;
            near += 1.0 / 9.0;
        }
    }
    vec2 inside = place / displayHalf;
    float around = (1.0 - inside.x * inside.x) * (1.0 - inside.y * inside.y);
    return amber * (radioLight * (2.6 * lit + 0.25 * near + 0.035 * around) + 0.05 * radioGlow * (0.4 + 0.6 * around));
}

void main()
{
    int kind = int(round(uv.x));
    if (kind == 9)
    {
        float soft = 1.0 - uv.y * uv.y;
        outColor = vec4(vec3(0.0), 0.75 * soft * soft * exp(-18.0 * max(normal.y - 0.02, 0.0)));
        return;
    }
    vec3 facing = normalize(normal);
    vec3 direction = normalize(worldPosition - eye);
    facing = kind == 7 && dot(facing, direction) > 0.0 ? -facing : facing;  // glass is seen from both sides
    vec3 ownFacing = transpose(mat3(model)) * facing;
    float rim = pow(1.0 - clamp(-dot(direction, facing), 0.0, 1.0), 4.0);
    vec3 mirrored = transpose(mat3(model)) * reflect(direction, facing);
    vec3 light = roomLight(worldPosition, facing);
    if (kind == 8)
    {
        // They are in the world, and so is their "local". Shiny plastic, that is a little soft, so that light gets around it. The floor
        // keeps it in the dark from below.
        light = mix(light, roomLight(worldPosition, vec3(0.0, 1.0, 0.0)) + 0.25 * roomLight(worldPosition, vec3(0.0, 0.0, -1.0)), 0.45);
        float open = mix(0.45, 1.0, smoothstep(-0.8, 0.6, facing.y));
        float lamps = pow(max(facing.y, 0.0), 6.0);
        outColor = vec4(toScreen(vec3(0.92, 0.62, 0.025) * light * open + (0.06 * lamps + 0.10 * rim) * light), 1.0);
        return;
    }
    bool elsewhere = kind >= 10;  // at the computer, so the ring is too far away
    light += elsewhere ? vec3(0.0) : ringLight(local, ownFacing);

    // The bright ring, as something smooth mirrors it.
    vec3 toRing = ring - local;
    float up = toRing.y / max(mirrored.y, 1e-3);
    float beside = length(toRing.xz - mirrored.xz * up);
    float shine = !elsewhere && mirrored.y > 0.05 && toRing.y > 0.0 ? 1.0 - smoothstep(0.008, 0.022, abs(beside - 0.069)) : 0.0;

    if (kind == 7)
    {
        vec3 color = lampColor * (0.04 + 0.30 * rim) + ringColor * lampPower * (0.25 * rim + 0.9 * shine) + 0.10 * light;
        outColor = vec4(toScreen(color), clamp(0.10 + 0.65 * rim + 0.6 * shine * lampPower, 0.0, 0.9));
        return;
    }
    if (kind == 5)
    {
        // Many small lamps behind a pane.
        float number = atan(local.x, local.z - ring.z) * 24.0 / 6.2832;
        float spot = length(vec2((fract(number) - 0.5) * 0.018, length(local.xz - ring.xz) - 0.069));
        outColor = vec4(toScreen(ringColor * lampPower * (1.2 + 3.5 * exp(-160.0 * spot)) + 0.05), 1.0);
        return;
    }
    if (kind == 6)
    {
        outColor = vec4(toScreen(vec3(0.10, 0.006, 0.004) * (0.4 + light) + vec3(2.4, 0.10, 0.05) * recording), 1.0);
        return;
    }

    vec3 paint = orange;
    vec3 inDish = vec3(0.0);
    float gloss = 0.05;
    float open = 1.0;
    if (kind == 1)
    {
        paint = vec3(0.20, 0.21, 0.22);
        gloss = 0.25;
    }
    else if (kind == 2)
    {
        paint = vec3(0.020, 0.021, 0.023);
    }
    else if (kind == 3)
    {
        paint = vec3(0.004, 0.005, 0.012);
        gloss = 0.5;
    }
    else if (kind == 4)
    {
        vec2 place = local.xz - dish.xz;
        bool grows = max(abs(place.x) - dishHalf.x, abs(place.y) - dishHalf.y) < 0.0;
        paint = jelly;
        gloss = 0.03;
        if (grows && ownFacing.y > 0.5)
        {
            paint = vec3(0.0);
            inDish = moldInDish(place, light);
        }
    }
    else if (kind == 10)
    {
        paint = vec3(0.60, 0.54, 0.41);
        gloss = 0.12;
    }
    else if (kind == 11)
    {
        vec2 place = local.xy - vec2(0.0, radioHalf.y);
        paint = vec3(0.035, 0.034, 0.033);
        vec2 toDisplay = displayHalf - abs(place - displayMiddle);
        if (min(toDisplay.x, toDisplay.y) > 0.0)
        {
            paint = vec3(0.006);
            gloss = 0.3;
            inDish = radioDisplay(place - displayMiddle);
        }
        else if (place.y < 0.002 && place.y > -0.061 && abs(place.x) < 0.120)
        {
            // The holes before the loudspeaker.
            vec2 hole = (fract(place / 0.0090 + 0.5) - 0.5) * 0.0090;
            float pixel = length(fwidth(place));
            float deep = 1.0 - smoothstep(0.0027 - 0.5 * pixel, 0.0027 + 0.5 * pixel, length(hole));
            paint = mix(vec3(0.34, 0.31, 0.24), vec3(0.010), mix(deep, 0.28, smoothstep(0.004, 0.010, pixel)));
        }
    }
    else if (kind == 12)
    {
        paint = vec3(0.030, 0.029, 0.028);
        gloss = 0.3;
    }
    else if (kind == 13)
    {
        paint = orange * (0.95 + 0.10 * softNoise(local * 40.0));
        if (local.y > wideTop - 0.01)
        {
            // Below the computer, its keyboard and the radio, whose display shines on what is before it.
            open *= 1.0 - 0.65 * exp(-14.0 * toRectangle(local.xz, vec2(0.0, 0.09), vec2(0.21, 0.13)));
            open *= 1.0 - 0.75 * exp(-22.0 * toRectangle(local.xz, vec2(0.0, 0.385), vec2(0.46, 0.125)));
            open *= 1.0 - 0.35 * exp(-7.0 * toRectangle(local.xz, vec2(0.0, -0.05), vec2(0.50, 0.22)));
            vec2 way = local.xz - radioPlace.xz;
            way = vec2(cos(radioYaw) * way.x - sin(radioYaw) * way.y, sin(radioYaw) * way.x + cos(radioYaw) * way.y);
            open *= 1.0 - 0.65 * exp(-30.0 * toRectangle(way, vec2(0.0), radioHalf.xz - 0.005));
            float before = way.y - radioHalf.z;
            light += 0.5 * amber * radioLight * smoothstep(0.0, 0.04, before) * exp(-10.0 * length(vec2(max(abs(way.x) - 0.09, 0.0), before)));
        }
        else if (local.y < wideTop - 0.044)
        {
            open = mix(0.35, 0.90, smoothstep(0.60, 0.0, local.y));
            open *= ownFacing.x < -0.5 && local.x > 0.0 ? 0.55 : 1.0;  // the inner side of the drawers
            open = ownFacing.z > 0.5 && local.z > 0.5 ? mix(open, 1.0, 0.6) : open;  // the drawers are at the front
        }
    }
    else if (kind == 14)
    {
        // Steel, with slots and two small lamps.
        paint = vec3(0.13, 0.14, 0.15);
        gloss = 0.1;
        open = 0.45;
        if (ownFacing.z > 0.5)
        {
            float slot = smoothstep(0.1, 0.5, sin(local.y * 260.0)) * step(abs(local.x), 0.14) * step(abs(local.y - 0.20), 0.09);
            paint *= 1.0 - 0.85 * slot;
            vec2 toLamp = vec2(abs(local.x - 0.12) - 0.014, local.y - 0.47);
            inDish = amber * 2.0 * recording * (1.0 - smoothstep(0.004, 0.006, length(toLamp)));
        }
    }
    if (kind == 0)
    {
        paint *= 0.95 + 0.10 * softNoise(local * 40.0);
    }

    // Things on the desk keep light away from what is right beside them, and the desk does from what is below it.
    if (!elsewhere && local.y < deskTop + 0.001 && ownFacing.y > 0.5 && local.y > deskTop - 0.01)
    {
        open *= 1.0 - 0.60 * exp(-28.0 * toRectangle(local.xz, dish.xz, dishHalf + 0.028));
        open *= 1.0 - 0.50 * exp(-40.0 * toRectangle(local.xz, vec2(-0.395, -0.16), vec2(0.086, 0.053)));
    }
    if (!elsewhere && local.y < deskTop - 0.044)
    {
        open *= mix(0.35, 0.85, smoothstep(0.45, 0.0, local.y));
        light -= ringLight(local, ownFacing);
    }
    vec3 color = inDish + paint * light * open + gloss * (rim * light + ringColor * lampPower * 1.2 * shine);
    outColor = vec4(toScreen(color), 1.0);
}
