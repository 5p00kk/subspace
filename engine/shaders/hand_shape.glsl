// The shape of one arm: the distance to a skeleton of rods, melted together where they
// meet. Everything is in the camera's frame.

#define FINGERS 5  // must match hands.cpp; the last one is the thumb
#define JOINTS 5

uniform vec4 joints[FINGERS * JOINTS];
uniform vec3 nails[FINGERS];
uniform vec4 wrist;
uniform vec4 elbow;
uniform vec3 handBack;
uniform vec3 cameraSun;
uniform bool cloth;  // drawing the sleeve, not the skin

const float sleeveStart = 0.17;  // part of the way from the wrist to the elbow
const float suitStart = 0.02;    // the same for the space suit

// Distance to a rod that is a.w thick at one end and b.w at the other.
float rod(vec3 p, vec4 a, vec4 b)
{
    vec3 along = b.xyz - a.xyz;
    float part = clamp(dot(p - a.xyz, along) / dot(along, along), 0.0, 1.0);
    return length(p - a.xyz - part * along) - mix(a.w, b.w, part);
}

// The smaller of two distances, with a rounded seam about "size" wide.
float melt(float a, float b, float size)
{
    float h = max(size - abs(a - b), 0.0) / size;
    return min(a, b) - 0.25 * h * h * size;
}

float fingerDistance(vec3 p, int finger)
{
    int j = finger * JOINTS;
    float d = rod(p, joints[j + 1], joints[j + 2]);
    d = melt(d, rod(p, joints[j + 2], joints[j + 3]), 0.004);
    return melt(d, rod(p, joints[j + 3], joints[j + 4]), 0.004);
}

// The skin with only one of the fingers, or all of them for -1.
float skinDistance(vec3 p, int finger)
{
    float palm = 1e9;
    float fingers = finger < 0 ? 1e9 : fingerDistance(p, finger);
    for (int i = 0; i < FINGERS; ++i)
    {
        palm = melt(palm, rod(p, joints[i * JOINTS], joints[i * JOINTS + 1]), 0.012);
        if (finger < 0)
        {
            fingers = min(fingers, fingerDistance(p, i));  // neighbouring fingers stay apart
        }
    }
    return melt(melt(palm, fingers, 0.009), rod(p, wrist, elbow), 0.018);
}

// The sleeve of the space suit, "x" from its cuff. Must match makeTube() in hand_mesh.cpp. The
// grooves are left out, they are too small for shadows.
float suitRadius(float x)
{
    return mix(0.0405, 0.0415 + 0.060 * max(x - 0.022, 0.0), smoothstep(0.0215, 0.0245, x));
}

float sleeveDistance(vec3 p)
{
    vec3 along = elbow.xyz - wrist.xyz;
    float size = length(along);
    along /= size;
    float way = dot(p - wrist.xyz, along) / size;
    vec3 fromAxis = p - wrist.xyz - way * size * along;

    if (onMoon)
    {
        float x = (way - suitStart) * size;
        vec2 beside = vec2(abs(length(fromAxis) - suitRadius(x)) - 0.0016, -x);
        return 0.8 * (length(max(beside, 0.0)) + min(max(beside.x, beside.y), 0.0)) - 0.0012;
    }

    // Far from the sleeve, a simple bound will do: folds are less than 5 mm deep.
    float widest = mix(0.034, 0.055, clamp((way - sleeveStart) / (1.0 - sleeveStart), 0.0, 1.0)) + 0.0045;
    float apart = max(length(fromAxis) - widest, (sleeveStart - way) * size);
    if (apart > 0.004)
    {
        return 0.7 * apart;
    }
    vec3 side = normalize(cross(along, handBack));
    float angle = atan(dot(fromAxis, side), dot(fromAxis, cross(side, along)));

    // Wide at the cuff, with folds that wind around the arm.
    float radius = mix(0.034, 0.055, clamp((way - sleeveStart) / (1.0 - sleeveStart), 0.0, 1.0));
    float folds = sin(way * size * 190.0 + 1.6 * sin(angle + 1.0) + 0.8 * sin(3.0 * angle));
    radius += 0.0016 * folds + 0.0012 * sin(2.0 * angle + way * 14.0);
    float tube = abs(length(fromAxis) - radius) - 0.0016;
    float cut = (sleeveStart - way) * size;
    return 0.7 * (length(max(vec2(tube, cut), 0.0)) + min(max(tube, cut), 0.0)) - 0.0008;
}

float armDistance(vec3 p)
{
    return min(skinDistance(p, -1), sleeveDistance(p));
}
