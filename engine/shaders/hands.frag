// One arm in front of the camera, made of triangles: see hands.vert. The shape is coarse
// compared to skin and cloth, so their detail is added here. Joined after hand_shape.glsl.

in vec3 atRest;
in vec3 place;
in vec3 facing;
in vec2 onCloth;
in float open;
in float sunny;

uniform float pixelSize;       // of a pixel, at distance 1
uniform mat4 worldFromCamera;
uniform vec3 sunDirection;     // in the world
uniform vec3 cameraUp;
uniform bool treeShadows;
uniform float layer;  // see hands_wool.vert

out vec4 outColor;

const vec3 skinColor = vec3(0.40, 0.235, 0.155);
const vec3 clothColor = vec3(0.30, 0.215, 0.140);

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

// Thick blue rubber: shiny, with soft folds where the fingers bend, and small ribs on the inside to hold things with.
vec3 gloveAt(vec3 p, inout vec3 normal, out float gloss)
{
    vec3 color = vec3(0.014, 0.078, 0.290);
    gloss = 0.75;
    float uneven = softNoise(p.xy * 260.0 + p.z * 190.0);
    vec3 smoothNormal = normal;
    for (int i = 0; i < FINGERS; ++i)
    {
        int j = i * JOINTS;
        for (int k = 1; k < JOINTS - 1; ++k)
        {
            vec4 joint = joints[j + k];
            vec3 along = normalize(joints[j + k + 1].xyz - joints[j + k - 1].xyz);
            float way = dot(p - joint.xyz, along);
            float near = length(p - joint.xyz) / joint.w;
            float turn = way * 1500.0 + 3.0 * uneven;
            float fold = (k == 1 ? 0.35 : 1.0) * exp(-0.8 * near * near);
            color *= 1.0 - 0.30 * fold * (0.5 + 0.5 * sin(turn));
            normal = normalize(normal - 0.50 * fold * cos(turn) * along);
        }
    }
    float inside = smoothstep(0.35, 0.65, -dot(smoothNormal, handBack));
    float seen = exp(-0.5 * pow(pixelSize * length(p) * 3000.0, 2.0));
    color *= 1.0 - 0.35 * inside * seen * (0.5 + 0.5 * sin(3000.0 * dot(p, normalize(wrist.xyz - elbow.xyz))));
    gloss *= 1.0 - 0.6 * inside;
    return color * (0.92 + 0.16 * softNoise(p.xy * 90.0 + p.z * 70.0));
}

// Fluffy red wool. Where hair is missing, wool_depth.frag has taken care of it: without a "discard" here
// the graphics card skips all that is hidden.
vec3 woolAt(inout vec3 normal)
{
    Hair hair = hairAt(atRest, length(place), layer);
    const vec2 e = vec2(0.00018, 0.0);
    float close = closeness(length(place));
    vec3 slope = vec3(hairiness(hair.root + e.xyy, close), hairiness(hair.root + e.yxy, close), hairiness(hair.root + e.yyx, close)) -
                 hairiness(hair.root, close);
    vec3 lean = 1.3 * slope + 0.35 * hair.tuft;
    normal = normalize(normal - lean + normal * dot(lean, normal));
    vec3 color = mix(vec3(0.42, 0.006, 0.012), vec3(0.70, 0.028, 0.030), hair.high);
    color *= 0.80 + 0.40 * quickNoise(atRest * 480.0 + 7.0);
    return color * mix(0.22, 1.10, smoothstep(0.0, 0.85, hair.high));  // little light gets down to the roots
}

const vec3 suitBlue = vec3(0.0150, 0.0205, 0.0315);
const vec3 suitSilver = vec3(0.50, 0.55, 0.62);

// Thick cloth of a space suit: wrinkled, with a fine weave.
vec3 suitCloth(vec3 p, inout vec3 normal)
{
    vec4 noise = mix(steepNoise(p * 130.0), steepNoise(p * 330.0), 0.35);
    float here = noise.x;
    normal = normalize(normal - 0.22 * (noise.yzw - normal * dot(noise.yzw, normal)));
    float seen = exp(-0.5 * pow(pixelSize * length(p) * 3600.0, 2.0));
    float weave = sin(3600.0 * (p.x + p.y)) * sin(3600.0 * (p.z - 0.5 * p.y));
    return suitBlue * (0.80 + 0.40 * here) * (1.0 + 0.22 * seen * weave);
}

// The edge of a plate that lies on the cloth, from how far outside of it we are. Returns 1 on it.
float plate(float outside, vec3 outwards, inout vec3 normal, inout vec3 color)
{
    float on = 1.0 - smoothstep(-0.0003, 0.0003, outside);
    color *= 1.0 - 0.65 * exp(-pow((outside - 0.0005) / 0.0006, 2.0));  // dark where they meet
    float round = exp(-pow((outside + 0.0007) / 0.0006, 2.0));
    normal = normalize(normal + 0.8 * round * on * (outwards - normal * dot(outwards, normal)));
    return on;
}

// How far outside of a rectangle with round corners, and which way is out.
vec3 besideRectangle(vec2 p, vec2 size, float corner)
{
    vec2 q = abs(p) - size + corner;
    vec2 way = max(q.x, q.y) > 0.0 ? normalize(max(q, 0.0) + 1e-6) : (q.x > q.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    return vec3(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner, way * sign(p));
}

// The glove of a space suit: dark blue cloth, silver plates on the back, and dark rubber to hold
// things with.
vec3 suitGloveAt(vec3 p, inout vec3 normal, out float gloss, out float metal)
{
    vec3 smoothNormal = normal;
    vec3 color = suitCloth(p, normal);
    gloss = 0.15;
    metal = 0.0;

    // The finger we are on.
    int finger = 0;
    int part = 1;
    float closest = 1e9;
    for (int i = 0; i < FINGERS; ++i)
    {
        for (int k = 1; k < JOINTS - 1; ++k)
        {
            float d = rod(p, joints[i * JOINTS + k], joints[i * JOINTS + k + 1]);
            if (d < closest)
            {
                closest = d;
                finger = i;
                part = k;
            }
        }
    }
    int j = finger * JOINTS;
    float onFinger = 1.0 - smoothstep(0.0005, 0.0030, closest);
    vec3 up = nails[finger];

    // Rolls of cloth where it bends.
    for (int k = 2; k < 4; ++k)
    {
        vec4 joint = joints[j + k];
        vec3 along = normalize(joints[j + k + 1].xyz - joints[j + k - 1].xyz);
        float way = dot(p - joint.xyz, along);
        float near = onFinger * (1.0 - smoothstep(0.0055, 0.0075, abs(way)));
        normal = normalize(normal - 0.55 * near * cos(way * 1750.0) * along);
        color *= 1.0 - 0.45 * near * pow(0.5 - 0.5 * sin(way * 1750.0), 2.0);
    }

    vec4 a = joints[j + part];
    vec4 b = joints[j + part + 1];
    vec3 along = normalize(b.xyz - a.xyz);
    vec3 side = normalize(cross(along, up));
    vec3 q = p - 0.5 * (a.xyz + b.xyz);
    float size = length(b.xyz - a.xyz);

    // A seam along both sides of every finger.
    float height = dot(q, normalize(cross(side, along)));
    float seam = onFinger * exp(-pow((height + 0.001) / 0.0005, 2.0));
    color *= 1.0 - 0.5 * seam;

    // Rubber below the fingers and on the fingertips, with small ribs.
    float below = onFinger * smoothstep(-0.0030, -0.0036, height);
    float tip = part == 3 ? onFinger * smoothstep(0.10, 0.14, dot(q, along) / size) : 0.0;
    float palm = (1.0 - onFinger) * smoothstep(-0.55, -0.65, dot(smoothNormal, handBack));
    float rubber = max(max(below, tip), palm);
    float ribs = sin(2600.0 * dot(p, palm > 0.5 ? normalize(wrist.xyz - elbow.xyz) : along));
    color = mix(color, vec3(0.007, 0.008, 0.010) * (1.0 + 0.35 * ribs), rubber);
    gloss = mix(gloss, 0.45, rubber);

    // A silver plate on the back of each of the first two parts of a finger.
    if (part < 3 && dot(smoothNormal, up) > 0.0 && onFinger > 0.5)
    {
        vec2 on = vec2(dot(q, side), dot(q, along) - (part == 1 ? 0.0015 : 0.0));
        vec3 beside = besideRectangle(on, vec2(0.58 * mix(a.w, b.w, 0.5), 0.5 * size - 0.0085), 0.0025);
        metal = plate(beside.x, beside.y * side + beside.z * along, normal, color);
    }

    // And a big one on the back of the hand.
    vec3 knuckles = 0.5 * (joints[1].xyz + joints[3 * JOINTS + 1].xyz);
    vec3 onwards = normalize(knuckles - wrist.xyz);
    vec3 across = normalize(cross(onwards, handBack));
    vec3 h = p - mix(wrist.xyz, knuckles, 0.52);
    if (dot(smoothNormal, handBack) > 0.2 && onFinger < 0.5)
    {
        float along2 = dot(h, onwards);
        vec3 beside = besideRectangle(vec2(dot(h, across) / (1.0 + 5.0 * along2), along2), vec2(0.0225, 0.0235), 0.0070);
        float big = plate(beside.x, beside.y * across + beside.z * onwards, normal, color);
        metal = max(metal, big);
        float groove = big * exp(-pow((along2 - 0.011) / 0.0005, 2.0));
        color *= 1.0 - 0.7 * groove;
        metal *= 1.0 - 0.7 * groove;
    }
    vec3 silver = 0.22 * suitSilver * (0.78 + 0.30 * quickNoise(p * 260.0 + 9.0));
    silver *= 1.0 - 0.35 * smoothstep(0.62, 0.75, quickNoise(p * 620.0 + 4.0));  // worn and dusty
    if (metal > 0.0)
    {
        color = mix(color, silver, metal);
        gloss = mix(gloss, 1.2, metal);
    }
    return color;
}

void main()
{
    vec3 p = place;
    vec3 direction = normalize(p);
    vec3 normal = normalize(facing);
    float gloss = 0.0;
    float metal = 0.0;
    vec3 color;
    if (onMoon && cloth)
    {
        // First the ring that the glove is locked into, then the sleeve.
        metal = 1.0 - smoothstep(0.0215, 0.0225, onCloth.x);
        vec3 smoothNormal = normal;
        color = suitCloth(p, normal);
        normal = normalize(mix(normal, smoothNormal, metal));
        vec3 silver = 0.22 * suitSilver * (0.85 + 0.25 * softNoise(vec2(onCloth.x * 1500.0, onCloth.y * 6.0)));
        silver *= 1.0 - 0.75 * exp(-pow((onCloth.x - 0.011) / 0.0014, 2.0));
        color = mix(color, silver, metal);
        color *= 1.0 - 0.6 * exp(-pow((onCloth.x - 0.0225) / 0.0012, 2.0));
        float band = smoothstep(0.0735, 0.0740, onCloth.x) * (1.0 - smoothstep(0.0830, 0.0835, onCloth.x));
        color = mix(color, 0.20 * suitSilver, band);
        gloss = mix(0.15, 1.2, metal);
    }
    else if (onMoon)
    {
        color = suitGloveAt(p, normal, gloss, metal);
    }
    else if (cloth)
    {
        // A coarse weave that fades out where it would be too fine to see.
        vec2 threads = vec2(onCloth.x * 2600.0, onCloth.y * 95.0);
        float weave = sin(threads.x) * sin(threads.y);
        color = clothColor * (1.0 + 0.16 * weave * exp(-0.5 * pow(pixelSize * length(p) * 2600.0, 2.0)));
        color *= 0.85 + 0.3 * softNoise(vec2(onCloth.x * 60.0, onCloth.y * 4.0));
        color = ugly ? vec3(0.10 * dot(color, vec3(1.0))) : color;
        color = lab ? vec3(1.05 * dot(color, vec3(1.0))) : color;  // a white coat
        color *= 1.0 - 0.35 * exp(-pow((onCloth.x - 0.009) / 0.0009, 2.0));  // the seam
    }
    else if (lab)
    {
        color = gloveAt(p, normal, gloss);
    }
    else if (onMountain)
    {
        color = woolAt(normal);
    }
    else
    {
        color = skinAt(p, normal, gloss);
        color *= 0.93 + 0.14 * softNoise(p.xy * 900.0 + p.z * 700.0);
        if (ugly)
        {
            // Pale dead skin, darker towards the fingertips, with veins showing through.
            float light = dot(color, vec3(0.4, 0.5, 0.1)) / 0.29;
            float reach = dot(p - wrist.xyz, normalize(wrist.xyz - elbow.xyz)) / 0.17;  // 1 at the fingertips
            float cloudy = 0.65 * softNoise(p.xy * 60.0 + p.z * 47.0) + 0.35 * softNoise(p.xy * 170.0 - p.z * 130.0);
            color = light * mix(vec3(0.175, 0.168, 0.162), vec3(0.098, 0.080, 0.080), smoothstep(0.35, 0.75, cloudy));

            vec2 bent = vec2(p.x + 0.35 * p.y, p.z) * vec2(75.0, 30.0) + 1.5 * cloudy;
            float vein = 1.0 - smoothstep(0.0, 0.055, abs(softNoise(bent) - 0.5));
            vein *= smoothstep(-1.2, 0.5, reach) * smoothstep(-0.1, 0.5, dot(normal, handBack));
            color = mix(color, vec3(0.022, 0.017, 0.022), 0.60 * vein);

            float dead = smoothstep(0.45, 1.05, reach + 0.45 * (cloudy - 0.5));
            color = mix(color, vec3(0.045, 0.030, 0.031), 0.75 * dead);
            gloss = 0.12;
        }
    }

    float sky = max(open, 0.15);
    float lit = sunny;
    if (treeShadows && lit > 0.0)
    {
        vec3 there = (worldFromCamera * vec4(p, 1.0)).xyz;
        if (onMountain)
        {
            // The light that gets here would hit the floor farther on, and for that we know it already.
            vec2 onFloor = there.xz - sunDirection.xz * (there.y / sunDirection.y);
            lit *= sunlightOnFloor(onFloor, vec2(0.0), vec2(0.0));
        }
        else
        {
            lit *= sunlightAt(there, sunDirection);
        }
    }

    if ((onMoon || onMountain) && lit > 0.0)
    {
        vec3 near = p / unitsPerRadius;
        vec4 point = worldFromCamera * vec4(near, hyperbolic ? sqrt(1.0 + dot(near, near)) : 1.0);
        vec4 sun = vec4(sunDirection, hyperbolic ? 1.0 : 0.0);
        lit *= moonShadow(point, hyperbolic ? directionTo(point, sun) : sun);
    }

    float facingSun = dot(normal, cameraSun);
    vec3 halfway = normalize(cameraSun - direction);
    float grazing = pow(1.0 - max(dot(normal, -direction), 0.0), 5.0);
    float shine = gloss * 0.35 * pow(max(dot(normal, halfway), 0.0), 40.0) * step(0.0, facingSun);
    vec3 light = lightSurface(color, facingSun, dot(normal, cameraUp), lit, sky, shine);
    if (onMountain && !cloth)
    {
        // Light shines through the tips of the hair, most of all at the edges.
        float edge = pow(1.0 - max(dot(normalize(facing), -direction), 0.0), 2.0);
        light += layer * color * (0.45 * sky + 1.1 * lit * max(0.4 + 0.6 * dot(direction, cameraSun), 0.0)) * (0.25 + edge);
        grazing = 0.0;
    }
    if (!cloth && !lab && !onMoon && !onMountain)
    {
        // Light travels a little way through skin and comes out red.
        float soft = max((facingSun + 0.35) / 1.35, 0.0) - max(facingSun, 0.0);
        light += (ugly ? 0.25 : 1.0) * color * vec3(0.9, 0.28, 0.12) * soft * (0.25 + 0.75 * lit);
    }
    if (onMoon)
    {
        light += color * vec3(0.38, 0.45, 0.56) * sky * (0.7 - 0.3 * dot(normal, cameraUp));  // from the bright ground
    }
    if (metal > 0.0)
    {
        // Silver shows what is around it: the glow around the sun, and the bright ground.
        vec3 mirrored = reflect(direction, normal);
        float upwards = dot(mirrored, cameraUp);
        vec3 around = mix(vec3(0.050, 0.060, 0.075), skyLight(mirrored, cameraUp, cameraSun), smoothstep(-0.15, 0.10, upwards));
        light += 0.9 * metal * suitSilver * sky * around;
    }
    light += grazing * (ugly ? 0.8 : 0.22) * sky * skyLight(reflect(direction, normal), cameraUp, cameraSun);
    outColor = vec4(toScreen(light), 1.0);
}
