// A cigarette and a ring, see hand_things.cpp. Joined after trees.glsl.

in vec3 local;
in vec3 inCamera;
in vec3 facing;
flat in float kind;

uniform float burningEnd;
uniform float pixelSize;       // of a pixel, at distance 1
uniform mat4 worldFromCamera;
uniform vec3 sunDirection;     // in the world
uniform vec3 cameraSun;
uniform vec3 cameraUp;
uniform bool treeShadows;

out vec4 outColor;

float toLine(vec2 p, vec2 a, vec2 b)
{
    vec2 along = b - a;
    return length(p - a - clamp(dot(p - a, along) / dot(along, along), 0.0, 1.0) * along);
}

// The owl from the cave: a diamond with its eye, and wings that spread to both sides. From
// about -1 to 1, with the top at +y.
float owl(vec2 p)
{
    p.x = abs(p.x);
    float d = toLine(p, vec2(0.0, 0.42), vec2(0.27, 0.02));
    d = min(d, toLine(p, vec2(0.27, 0.02), vec2(0.0, -0.40)));
    d = min(d, toLine(p, vec2(0.0, 0.42), vec2(0.30, 0.66)));
    d = min(d, toLine(p, vec2(0.30, 0.66), vec2(0.72, 0.14)));
    d = min(d, toLine(p, vec2(0.72, 0.14), vec2(0.50, -0.42)));
    d = min(d, toLine(p, vec2(0.50, -0.42), vec2(0.27, 0.02)));
    d = min(d, toLine(p, vec2(0.0, -0.40), vec2(0.20, -0.70)));
    return min(d, length(p - vec2(0.0, 0.02)) - 0.03);
}

void main()
{
    vec3 direction = normalize(inCamera);
    vec3 normal = normalize(facing);
    normal *= dot(normal, direction) > 0.0 ? -1.0 : 1.0;
    float pixel = pixelSize * length(inCamera);
    vec3 color;
    vec3 glow = vec3(0.0);
    vec3 mirror = vec3(0.04);
    float gloss = 0.05;
    if (kind == 0.0)
    {
        // Filter, white paper, and ash with embers in it.
        float around = atan(local.x, local.z);
        float ragged = 0.0012 * (softNoise(vec2(around * 2.0, 3.0)) - 0.5);
        float toEnd = burningEnd - local.y + ragged;
        float speckles = softNoise(vec2(around * 5.0, local.y * 1500.0));
        color = vec3(0.74, 0.72, 0.67) * (0.95 + 0.05 * sin(local.y * 6000.0));
        vec3 filter = mix(vec3(0.56, 0.31, 0.11), vec3(0.72, 0.47, 0.20), smoothstep(0.55, 0.75, speckles));
        color = mix(filter, color, smoothstep(-pixel, pixel, local.y + 0.003));
        color *= 1.0 - 0.6 * exp(-pow((local.y + 0.0022) / 0.0004, 2.0));
        color = mix(color, vec3(0.055, 0.035, 0.022), smoothstep(0.0105, 0.0085, toEnd));  // singed
        float ash = smoothstep(0.0082, 0.0074, toEnd);
        color = mix(color, vec3(0.23, 0.22, 0.21) * (0.5 + speckles), ash);
        float cracks = smoothstep(0.42, 0.75, softNoise(vec2(around * 3.0, local.y * 900.0)));
        float ember = exp(-pow((toEnd - 0.0072) / 0.0013, 2.0)) + 0.35 * ash * cracks;
        glow = vec3(0.75, 0.035, 0.008) * ember;
    }
    else if (kind == 3.0)
    {
        color = vec3(0.42, 0.41, 0.40);
    }
    else
    {
        color = vec3(0.50, 0.31, 0.075);
        mirror = vec3(1.0, 0.70, 0.27);
        gloss = 1.6;
        if (kind == 2.0)
        {
            // Green stone with the owl in gold.
            vec2 p = vec2(-local.x, local.z) / 0.0066;
            float cloud = 0.6 * softNoise(p * 2.3 + 4.0) + 0.4 * softNoise(p * 7.0);
            float edge = max(pixel / 0.0066, 0.02);
            float line = 1.0 - smoothstep(0.045, 0.045 + edge, owl(p * 1.18));
            color = mix(mix(vec3(0.010, 0.085, 0.040), vec3(0.045, 0.22, 0.10), cloud), color, line);
            mirror = mix(vec3(0.10), mirror, line);
            gloss = 0.9;
        }
    }

    float lit = 1.0;
    if (treeShadows)
    {
        lit = sunlightAt((worldFromCamera * vec4(inCamera, 1.0)).xyz, sunDirection);
    }
    if (cave)
    {
        lit *= caveBeam((worldFromCamera * vec4(inCamera, 1.0)).xyz);
    }
    float facingSun = dot(normal, cameraSun);
    vec3 halfway = normalize(cameraSun - direction);
    float shine = gloss * 0.6 * pow(max(dot(normal, halfway), 0.0), 60.0) * step(0.0, facingSun);
    vec3 light = lightSurface(color, facingSun, dot(normal, cameraUp), lit, 1.0, shine);
    float grazing = pow(1.0 - max(dot(normal, -direction), 0.0), 5.0);
    light += mix(mirror, vec3(1.0), 0.6 * grazing) * (kind == 0.0 || kind == 3.0 ? 0.3 : 0.75) * skyLight(reflect(direction, normal), cameraUp, cameraSun);
    outColor = vec4(toScreen(light + glow), 1.0);
}
