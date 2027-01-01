// One arm in front of the camera, made of triangles: see hands.vert. The shape is coarse
// compared to skin and cloth, so their detail is added here. Joined after hand_shape.glsl.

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

// Yellow rubber: smooth and shiny, with wrinkles where the fingers bend.
vec3 gloveAt(vec3 p, out float gloss)
{
    vec3 color = vec3(0.60, 0.37, 0.018);
    gloss = 0.9;
    for (int i = 0; i < FINGERS; ++i)
    {
        int j = i * JOINTS;
        for (int k = 1; k < JOINTS - 1; ++k)
        {
            vec4 joint = joints[j + k];
            vec3 along = normalize(joints[j + k + 1].xyz - joints[j + k - 1].xyz);
            float way = dot(p - joint.xyz, along);
            float near = length(p - joint.xyz) / joint.w;
            float wrinkle = 0.5 + 0.5 * sin(way * 2600.0 + 5.0 * softNoise(p.xy * 260.0 + p.z * 190.0));
            color *= 1.0 - 0.20 * wrinkle * exp(-0.7 * near * near);
        }
    }
    return color * (0.94 + 0.12 * softNoise(p.xy * 90.0 + p.z * 70.0));
}

void main()
{
    vec3 p = place;
    vec3 direction = normalize(p);
    vec3 normal = normalize(facing);
    float gloss = 0.0;
    vec3 color;
    if (cloth)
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
        color = gloveAt(p, gloss);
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
        lit *= sunlightAt((worldFromCamera * vec4(p, 1.0)).xyz, sunDirection);
    }

    if (cave)
    {
        lit *= caveBeam((worldFromCamera * vec4(p, 1.0)).xyz);
    }

    float facingSun = dot(normal, cameraSun);
    vec3 halfway = normalize(cameraSun - direction);
    float grazing = pow(1.0 - max(dot(normal, -direction), 0.0), 5.0);
    float shine = gloss * 0.35 * pow(max(dot(normal, halfway), 0.0), 40.0) * step(0.0, facingSun);
    vec3 light = lightSurface(color, facingSun, dot(normal, cameraUp), lit, sky, shine);
    if (!cloth && !lab)
    {
        // Light travels a little way through skin and comes out red.
        float soft = max((facingSun + 0.35) / 1.35, 0.0) - max(facingSun, 0.0);
        light += (ugly ? 0.25 : 1.0) * color * vec3(0.9, 0.28, 0.12) * soft * (0.25 + 0.75 * lit);
    }
    light += grazing * (ugly ? 0.8 : 0.22) * sky * skyLight(reflect(direction, normal), cameraUp, cameraSun);
    outColor = vec4(toScreen(light), 1.0);
}
