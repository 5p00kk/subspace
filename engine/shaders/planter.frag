// The planter in the lab. All of it is lit in flat coordinates, in every space. Joined after lab.glsl.

const int casePart = 0;  // must match planter.vert
const int soilPart = 1;
const int grassPart = 2;

uniform int planterPart;
uniform sampler2D soilColors;  // see planter_soil.frag
uniform sampler2D soilSlopes;
uniform vec4 eye;
vec3 eyePlace;  // the same in flat coordinates
uniform float pixelWidth;

in vec3 place;
in vec3 facing;
in vec2 detail;

out vec4 outColor;

// What brushed steel mirrors: the white room, with soft lamps.
vec3 roomAround(vec3 from, vec3 direction, float lamps)
{
    vec3 color = mix(vec3(0.62, 0.64, 0.66), vec3(0.34, 0.35, 0.36), smoothstep(0.05, -0.35, direction.y));
    if (direction.y > 0.05)
    {
        vec2 above = from.xz + direction.xz * (roomSize.y - from.y) / direction.y;
        vec2 lamp = abs(above - vec2(6.0, 5.2) * clamp(round(above / vec2(6.0, 5.2)), -1.0, 1.0));
        vec2 pane = smoothstep(vec2(1.0), vec2(-0.5), lamp - vec2(1.42, 0.52));
        color += lamps * 1.5 * pane.x * pane.y * smoothstep(0.05, 0.4, direction.y);
    }
    return color;
}

vec3 caseColor(vec3 normal, vec3 toEye, float pixel, float shadow)
{
    bool onSide = abs(normal.y) < 0.5;
    bool alongX = abs(place.x) < abs(place.z);  // the edge that we are at
    float along = alongX ? place.x : place.z;
    float across = onSide ? place.y : max(abs(place.x), abs(place.z));

    // Fine lines from brushing, which also bend the reflections a little.
    float seen = 1.0 - smoothstep(0.0015, 0.008, pixel);
    float brushed = mix(0.5, 0.6 * planterNoise(vec2(along * 7.0, across * 620.0)) + 0.4 * planterNoise(vec2(along * 23.0 + 9.0, across * 1400.0)), seen);
    float stains = planterPatches(vec2(along * 2.1, across * 5.0) + 40.0);
    normal = normalize(normal + vec3(0.0, onSide ? 0.10 * (brushed - 0.5) : 0.0, 0.0));
    vec3 steel = vec3(0.60, 0.615, 0.63) * (0.86 + 0.28 * brushed) * (0.90 + 0.20 * stains);

    float open = 1.0;
    float outside = max(abs(place.x), abs(place.z)) - planterSize;
    if (outside > 0.05 && place.y < 0.284)
    {
        // Under the lip and close to the floor it is darker, and the base stands back.
        open *= 1.0 - 0.60 * exp(-26.0 * (0.283 - place.y)) * step(0.055, place.y);
        open *= place.y < 0.056 ? 0.16 : 1.0 - 0.45 * exp(-13.0 * (place.y - 0.055));
        if (onSide && place.y > 0.056)
        {
            // Three sheets on each side, held by screws beside the gaps.
            float gap = abs(along) - 0.5;
            steel *= 1.0 - 0.80 * lineAt(gap, 0.0025, pixel);
            steel *= 1.0 + 0.25 * lineAt(abs(gap) - 0.005, 0.0018, pixel);
            vec2 screw = vec2(abs(gap) - 0.035, abs(place.y - 0.165) - 0.075);
            float far = length(screw);
            float turn = 6.28 * planterRandom(vec2(round(along * 10.0), round(place.y * 10.0)));
            float slot = lineAt(dot(screw, vec2(cos(turn), sin(turn))), 0.0012, pixel);
            float head = 1.0 - smoothstep(0.0085 - pixel, 0.0085 + pixel, far);
            steel = mix(steel, vec3(0.50) * (1.0 + 30.0 * screw.y) * (1.0 - 0.75 * slot), head);
            steel *= 1.0 - 0.55 * lineAt(far - 0.0095, 0.0015, pixel);
        }
    }
    if (outside < 0.002 && place.y < 0.345)
    {
        open *= mix(0.30, 1.0, smoothstep(0.27, 0.345, place.y));  // the inside, above the soil
    }
    // The round edges are so thin that their highlights would flicker from afar.
    float level = max(abs(normal.y), max(abs(normal.x), abs(normal.z)));
    float lamps = mix(1.0 - smoothstep(0.0010, 0.0035, pixel), 1.0, smoothstep(0.97, 0.995, level));
    vec3 color = steel * (0.45 * labLight(place, normal, shadow) + 0.62 * roomAround(place, reflect(-toEye, normal), lamps) * mix(0.6, 1.0, shadow));
    return color * open;
}

vec3 soilColor(float pixel, float shadow)
{
    vec2 onPicture = 0.5 * place.xz / soilReach + 0.5;
    vec3 color = texture(soilColors, onPicture).rgb;
    vec2 slope = texture(soilSlopes, onPicture).rg;
    vec3 normal = normalize(vec3(-slope.x, 1.0, -slope.y));
    color *= color;

    // Finer grains than the picture can hold, from close up.
    float near = 1.0 - smoothstep(0.0006, 0.0025, pixel);
    color *= 1.0 + near * 0.7 * (planterNoise(place.xz * 620.0) - 0.5);

    // The lamps are everywhere, so one side is made a little brighter to bring out the crumbs.
    float side = max(dot(normal, normalize(vec3(0.35, 1.0, 0.45))), 0.0);
    return color * labLight(place, normal, shadow) * (0.40 + 0.80 * side);
}

vec3 grassColor(vec3 normal, vec3 toEye, float shadow)
{
    vec3 color = mix(vec3(0.070, 0.150, 0.022), vec3(0.165, 0.265, 0.050), detail.y);
    color = mix(color, vec3(0.270, 0.245, 0.095), smoothstep(0.90, 0.97, detail.y));  // a few are dry
    color *= 0.85 + 0.45 * detail.x;
    color *= 1.0 - 0.25 * smoothstep(0.35, 0.0, abs(dot(normal, toEye)));
    vec3 up = normalize(vec3(0.6 * normal.x, abs(normal.y) + 0.55, 0.6 * normal.z));
    float open = mix(0.22, 1.0, smoothstep(0.0, 0.65, detail.x));
    vec3 light = labLight(place, up, shadow);
    return color * light * open + 0.05 * open * shadow * pow(max(dot(normal, normalize(toEye + vec3(0.0, 1.0, 0.0))), 0.0), 18.0);
}

void main()
{
    eyePlace = intoFlat(eye);
    vec3 way = eyePlace - place;
    float far = length(way);
    vec3 toEye = way / far;
    vec3 normal = normalize(facing);
    normal = planterPart == grassPart && dot(normal, toEye) < 0.0 ? -normal : normal;
    float pixel = max(pixelWidth * far / max(abs(dot(planterPart == grassPart ? toEye : normal, toEye)), 0.20), 1e-4);

    float size = 2.0 * shadowReach;
    float level = max(log2(pixel * float(textureSize(sandShadow, 0).x) / size), 0.0);
    float shadow = mix(0.35, 1.0, textureLod(sandShadow, place.xz / size + 0.5, level).r);

    vec3 color = planterPart == casePart ? caseColor(normal, toEye, pixel, shadow) : planterPart == soilPart ? soilColor(pixel, shadow) : grassColor(normal, toEye, shadow);
    outColor = vec4(toScreen(color), 1.0);
}
