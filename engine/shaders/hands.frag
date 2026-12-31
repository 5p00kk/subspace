
// One arm in front of the camera. Its shape is the distance to a skeleton of rods,
// melted together where they meet, and each pixel walks along its ray until that
// distance is zero. Everything is in the camera's frame. Joined after trees.glsl.

#define FINGERS 5  // must match hands.cpp; the last one is the thumb
#define JOINTS 5

in vec2 screen;

uniform vec2 halfView;
uniform float pixelSize;       // of a pixel, at distance 1
uniform mat4 worldFromCamera;
uniform vec3 sunDirection;     // in the world
uniform vec3 cameraSun;
uniform vec3 cameraUp;
uniform bool treeShadows;

uniform vec4 joints[FINGERS * JOINTS];
uniform vec3 nails[FINGERS];
uniform vec4 wrist;
uniform vec4 elbow;
uniform vec3 handBack;
uniform vec3 boxLow;   // around the whole arm
uniform vec3 boxHigh;

out vec4 outColor;

const vec3 skinColor = vec3(0.40, 0.235, 0.155);
const vec3 clothColor = vec3(0.30, 0.215, 0.140);
const float sleeveStart = 0.17;  // part of the way from the wrist to the elbow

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

// Which fingers this pixel needs to look at: bit i stands for finger i.
int nearFingers = 31;

// How close the line from the eye along "direction" passes to the rod from a to b.
float passRod(vec3 direction, vec3 a, vec3 b)
{
    // Drop everything along the line; what remains is the distance from a point to a
    // flat stretch.
    vec3 from = a - dot(a, direction) * direction;
    vec3 along = b - dot(b, direction) * direction - from;
    float part = clamp(-dot(from, along) / max(dot(along, along), 1e-12), 0.0, 1.0);
    return length(from + part * along);
}

float skinDistance(vec3 p)
{
    float palm = 1e9;
    float fingers = 1e9;
    for (int i = 0; i < FINGERS; ++i)
    {
        if ((nearFingers & (1 << i)) == 0)
        {
            continue;
        }
        int j = i * JOINTS;
        palm = melt(palm, rod(p, joints[j], joints[j + 1]), 0.012);
        float finger = rod(p, joints[j + 1], joints[j + 2]);
        finger = melt(finger, rod(p, joints[j + 2], joints[j + 3]), 0.004);
        finger = melt(finger, rod(p, joints[j + 3], joints[j + 4]), 0.004);
        fingers = min(fingers, finger);  // neighbouring fingers stay apart
    }
    float arm = rod(p, wrist, elbow);
    return melt(melt(palm, fingers, 0.009), arm, 0.018);
}

// "place" is where we are on the sleeve: along it, and around it.
float sleeveDistance(vec3 p, out vec2 place)
{
    vec3 along = elbow.xyz - wrist.xyz;
    float size = length(along);
    along /= size;
    float way = dot(p - wrist.xyz, along) / size;
    vec3 fromAxis = p - wrist.xyz - way * size * along;

    // Far from the sleeve, a simple bound will do: folds are less than 5 mm deep.
    float widest = mix(0.034, 0.055, clamp((way - sleeveStart) / (1.0 - sleeveStart), 0.0, 1.0)) + 0.0045;
    float apart = max(length(fromAxis) - widest, (sleeveStart - way) * size);
    if (apart > 0.004)
    {
        place = vec2(0.0);
        return 0.7 * apart;
    }
    vec3 side = normalize(cross(along, handBack));
    float angle = atan(dot(fromAxis, side), dot(fromAxis, cross(side, along)));
    place = vec2(way * size, angle);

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
    vec2 place;
    return min(skinDistance(p), sleeveDistance(p, place));
}

vec3 normalAt(vec3 p)
{
    const vec2 e = vec2(1.0, -1.0) * 0.0006;
    return normalize(e.xyy * armDistance(p + e.xyy) + e.yyx * armDistance(p + e.yyx) +
                     e.yxy * armDistance(p + e.yxy) + e.xxx * armDistance(p + e.xxx));
}

// Whether the sun reaches the point past the arm itself, with soft edges.
float ownShadow(vec3 p, vec3 normal)
{
    float lit = 1.0;
    float way = 0.004;
    vec3 from = p + 0.0015 * normal;
    for (int i = 0; i < 10 && way < 0.14; ++i)
    {
        float d = armDistance(from + way * cameraSun);
        lit = min(lit, 0.5 + 0.5 * d / (0.05 * way));
        if (lit <= 0.0)
        {
            return 0.0;
        }
        way += clamp(d, 0.005, 0.025);
    }
    return smoothstep(0.0, 1.0, lit);
}

// Skin: creases over the joints, fingernails and small unevenness.
vec3 skinAt(vec3 p, inout vec3 normal, out float gloss)
{
    vec3 color = skinColor;
    gloss = 0.22;

    // Paler towards the palm, redder at the knuckles and fingertips.
    color = mix(color * vec3(1.18, 1.10, 1.08), color, smoothstep(-0.5, 0.4, dot(normal, handBack)));
    for (int i = 0; i < FINGERS; ++i)
    {
        int j = i * JOINTS;
        for (int k = 1; k < JOINTS; ++k)
        {
            vec4 joint = joints[j + k];
            float near = length(p - joint.xyz) / joint.w;
            color = mix(color, color * vec3(1.16, 0.84, 0.80), 0.55 * exp(-0.8 * near * near));
            if (k == 2 || k == 3)
            {
                vec3 along = normalize(joints[j + k + 1].xyz - joints[j + k - 1].xyz);
                float way = dot(p - joint.xyz, along);
                float top = smoothstep(0.3, 0.9, dot(normal, nails[i])) * step(near, 2.0);
                float crease = exp(-pow(way / 0.0006, 2.0)) + 0.7 * exp(-pow((way - 0.0024) / 0.0005, 2.0)) +
                               0.7 * exp(-pow((way + 0.0024) / 0.0005, 2.0));
                color *= 1.0 - 0.28 * top * crease;
            }
        }

        // The nail is a rounded patch on top of the last bit of the finger.
        vec4 tip = joints[j + JOINTS - 1];
        vec3 along = normalize(tip.xyz - joints[j + JOINTS - 2].xyz);
        vec3 side = cross(along, nails[i]);
        vec3 q = p - tip.xyz;
        if (dot(q, nails[i]) > 0.0 && length(q) < 1.6 * tip.w)  // not on a knuckle above it
        {
            vec2 onNail = vec2(dot(q, side) / (0.78 * tip.w), (dot(q, along) + 0.15 * tip.w) / (1.05 * tip.w));
            float inside = pow(abs(onNail.x), 3.0) + pow(abs(onNail.y), 3.0);
            float nail = 1.0 - smoothstep(0.85, 1.0, inside);
            float rim = smoothstep(0.75, 0.95, inside) * (1.0 - smoothstep(1.0, 1.35, inside));
            color *= 1.0 - 0.30 * rim;
            color = mix(color, skinColor * vec3(1.45, 1.55, 1.70), 0.75 * nail);
            color = mix(color, vec3(0.62, 0.50, 0.40), nail * smoothstep(0.55, 0.75, onNail.y));
            gloss = mix(gloss, 0.8, nail);
        }
    }
    return color;
}

void main()
{
    vec3 direction = normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0));

    // Skip the pixels that are nowhere near this arm.
    float way = enterBox(boxLow, boxHigh, vec3(0.0), invert(direction), 1e9);
    if (way > 1e29)
    {
        discard;
    }

    // Then find out which fingers it can touch, with room for the melting. If it misses
    // the arm as well, there is nothing to draw.
    nearFingers = 0;
    for (int i = 0; i < FINGERS; ++i)
    {
        for (int j = i * JOINTS; j < i * JOINTS + JOINTS - 1; ++j)
        {
            if (passRod(direction, joints[j].xyz, joints[j + 1].xyz) < max(joints[j].w, joints[j + 1].w) + 0.012)
            {
                nearFingers |= 1 << i;
            }
        }
    }
    if (nearFingers == 0 && passRod(direction, wrist.xyz, elbow.xyz) > 0.066)
    {
        discard;
    }

    // Remember the closest miss: pixels at the rim are only partly covered.
    way = max(way, 0.03);
    float closest = 1e9;
    float closestWay = way;
    for (int i = 0; i < 72; ++i)
    {
        float d = armDistance(way * direction);
        float inPixels = d / (pixelSize * way);
        if (inPixels < closest)
        {
            closest = inPixels;
            closestWay = way;
        }
        if (inPixels < 0.15 || way > 0.9)
        {
            break;
        }
        way += d;
    }
    float cover = 1.0 - smoothstep(0.2, 1.1, closest);
    if (cover <= 0.0)
    {
        discard;
    }

    vec3 p = closestWay * direction;
    vec3 normal = normalAt(p);
    vec2 place;
    bool cloth = sleeveDistance(p, place) < skinDistance(p);
    float gloss = 0.0;
    vec3 color;
    if (cloth)
    {
        // A coarse weave that fades out where it would be too fine to see.
        vec2 threads = vec2(place.x * 2600.0, place.y * 95.0);
        float weave = sin(threads.x) * sin(threads.y);
        color = clothColor * (1.0 + 0.16 * weave * exp(-0.5 * pow(pixelSize * way * 2600.0, 2.0)));
        color *= 0.85 + 0.3 * skyNoise(vec2(place.x * 60.0, place.y * 4.0));
        color = ugly ? vec3(0.10 * dot(color, vec3(1.0))) : color;
        float hem = place.x - sleeveStart * length(elbow.xyz - wrist.xyz);
        color *= 1.0 - 0.35 * exp(-pow((hem - 0.009) / 0.0009, 2.0));  // the seam
    }
    else
    {
        color = skinAt(p, normal, gloss);
        color *= 0.93 + 0.14 * skyNoise(p.xy * 900.0 + p.z * 700.0);
        if (ugly)
        {
            // Pale dead skin, darker towards the fingertips, with veins showing through.
            float light = dot(color, vec3(0.4, 0.5, 0.1)) / 0.29;
            float reach = dot(p - wrist.xyz, normalize(wrist.xyz - elbow.xyz)) / 0.17;  // 1 at the fingertips
            float cloudy = 0.65 * skyNoise(p.xy * 60.0 + p.z * 47.0) + 0.35 * skyNoise(p.xy * 170.0 - p.z * 130.0);
            color = light * mix(vec3(0.175, 0.168, 0.162), vec3(0.098, 0.080, 0.080), smoothstep(0.35, 0.75, cloudy));

            vec2 bent = vec2(p.x + 0.35 * p.y, p.z) * vec2(75.0, 30.0) + 1.5 * cloudy;
            float vein = 1.0 - smoothstep(0.0, 0.055, abs(skyNoise(bent) - 0.5));
            vein *= smoothstep(-1.2, 0.5, reach) * smoothstep(-0.1, 0.5, dot(normal, handBack));
            color = mix(color, vec3(0.022, 0.017, 0.022), 0.60 * vein);

            float dead = smoothstep(0.45, 1.05, reach + 0.45 * (cloudy - 0.5));
            color = mix(color, vec3(0.045, 0.030, 0.031), 0.75 * dead);
            gloss = 0.12;
        }
    }

    // Less light gets into the gaps between the fingers.
    float open = 1.0;
    for (int i = 1; i <= 3; ++i)
    {
        float reach = 0.006 * float(i);
        open -= 0.30 * (1.0 - clamp(armDistance(p + reach * normal) / reach, 0.0, 1.0));
    }
    open = max(open, 0.15);

    nearFingers = 31;  // any finger can throw a shadow here
    float lit = dot(normal, cameraSun) > -0.4 ? ownShadow(p, normal) : 0.0;
    if (treeShadows && lit > 0.0)
    {
        lit *= sunlightAt((worldFromCamera * vec4(p, 1.0)).xyz, sunDirection);
    }

    float facingSun = dot(normal, cameraSun);
    vec3 halfway = normalize(cameraSun - direction);
    float grazing = pow(1.0 - max(dot(normal, -direction), 0.0), 5.0);
    float shine = gloss * 0.35 * pow(max(dot(normal, halfway), 0.0), 40.0) * step(0.0, facingSun);
    vec3 light = lightSurface(color, facingSun, dot(normal, cameraUp), lit, open, shine);
    if (!cloth)
    {
        // Light travels a little way through skin and comes out red.
        float soft = max((facingSun + 0.35) / 1.35, 0.0) - max(facingSun, 0.0);
        light += (ugly ? 0.25 : 1.0) * color * vec3(0.9, 0.28, 0.12) * soft * (0.25 + 0.75 * lit);
    }
    light += grazing * (ugly ? 0.8 : 0.22) * open * skyLight(reflect(direction, normal), cameraUp, cameraSun);
    outColor = vec4(toScreen(light), cover);
}
