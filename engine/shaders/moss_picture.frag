// Paints a piece of moss, or of wet stone, that fits beside itself, once. Joined after seamless.glsl.

uniform bool stones;

in vec2 screen;

layout(location = 0) out vec4 outColor;    // the square root of a third of how much brighter than usual it is, and its height from 0 to 1
layout(location = 1) out float outHeight;  // in units

// A few small fallen leaves: how much one covers, from 0 to 1, where we are across it, and a random number.
vec3 fallenLeaf(vec2 place, float count, float share)
{
    vec2 position = place * count;
    vec2 cell = floor(position);
    float number = seamlessRandom(cell + 5.0, count);
    if (number > share)
    {
        return vec3(0.0);
    }
    float angle = 6.2831853 * seamlessRandom(cell + 23.0, count);
    vec2 way = position - cell - 0.5;
    way = vec2(cos(angle) * way.x + sin(angle) * way.y, cos(angle) * way.y - sin(angle) * way.x);
    way.y += 0.5 * way.x * way.x;
    float wide = 0.15 * sqrt(max(1.0 - pow(way.x / 0.40, 2.0), 0.0)) * (1.0 - 0.9 * way.x);
    return vec3(smoothstep(0.0, 0.02, wide - abs(way.y)), way.y, seamlessRandom(cell + 71.0, count));
}

void paintMoss(vec2 place)
{
    vec2 bend = vec2(seamlessNoise(place, 130.0), seamlessNoise(place + 0.37, 130.0)) - 0.5;

    // Cushions of tiny stars, and between them a longer kind like small feathers.
    float cushions = 0.50 * seamlessNoise(place, 21.0) + 0.32 * seamlessNoise(place, 53.0) + 0.18 * seamlessNoise(place, 117.0);
    vec3 star = seamlessHeaps(place + 0.0030 * bend, 215.0);
    vec3 leaf = seamlessHeaps(place + 0.0012 * bend, 470.0);
    float starUp = 0.0062 * star.x + 0.0026 * leaf.x;
    float starOpen = (0.34 + 0.95 * star.x) * (0.55 + 0.75 * leaf.x);

    vec2 flow = place + 0.012 * vec2(seamlessNoise(place, 31.0), seamlessNoise(place + 0.61, 31.0));
    float strands = max(seamlessNoise(vec2(flow.x + flow.y, flow.y - flow.x) * vec2(1.0, 0.25), 620.0), seamlessNoise(vec2(flow.x - 2.0 * flow.y, 2.0 * flow.x + flow.y) * vec2(0.25, 1.0), 440.0));
    vec3 clump = seamlessHeaps(place + 0.006 * bend, 96.0);
    float featherUp = 0.0120 * clump.x + 0.0060 * strands;
    float featherOpen = (0.42 + 0.72 * clump.x) * (0.25 + 1.25 * strands * strands);

    float feathers = smoothstep(0.47, 0.57, seamlessPatches(place, 7.0) + 0.10 * (star.x - 0.5));
    float up = 0.016 * cushions + mix(starUp, featherUp, feathers);
    float open = mix(starOpen, featherOpen, feathers) * (0.55 + 0.90 * cushions);
    vec3 tint = mix(vec3(0.96, 1.00, 0.92), vec3(1.16, 1.02, 0.84), feathers);
    tint *= mix(vec3(0.84, 0.94, 0.98), vec3(1.18, 1.08, 0.86), 0.6 * star.y + 0.4 * seamlessNoise(place, 41.0));

    vec3 color = 1.25 * tint * open;
    vec3 fallen = fallenLeaf(place, 40.0, 0.035);
    vec3 dry = mix(vec3(1.75, 0.90, 0.60), vec3(2.10, 1.45, 0.70), fallen.z) * (0.75 + 0.35 * seamlessNoise(place, 300.0));
    dry *= 1.0 - 0.45 * exp(-pow(fallen.y / 0.018, 2.0));
    color = mix(color, dry, fallen.x);
    up = mix(up, up * 0.3 + 0.020, fallen.x);

    outColor = vec4(sqrt(clamp(color / 3.0, 0.0, 1.0)), clamp(up / 0.034, 0.0, 1.0));
    outHeight = up;
}

void paintStone(vec2 place)
{
    vec2 bend = vec2(seamlessPatches(place, 9.0), seamlessPatches(place + 0.43, 9.0)) - 0.5;
    float rough = seamlessPatches(place, 23.0);
    float grain = 0.5 * seamlessNoise(place, 260.0) + 0.5 * seamlessNoise(place, 470.0);
    vec3 pits = seamlessHeaps(place + 0.016 * bend, 150.0);
    float pit = smoothstep(0.55, 0.85, pits.x) * smoothstep(0.66, 0.90, pits.y);

    // Cracks where the pieces of a broken slab meet, and not everywhere.
    vec3 pieces = seamlessHeaps(place + 0.11 * bend + 0.008 * (grain - 0.5), 4.0);
    float crack = (1.0 - smoothstep(0.002, 0.016, pieces.z)) * smoothstep(0.42, 0.58, seamlessNoise(place, 6.0));

    // Pale rounds of lichen with a darker middle.
    vec3 round3 = seamlessHeaps(place + 0.012 * bend, 19.0);
    float lichen = step(0.66, round3.y) * smoothstep(0.34, 0.60, round3.x + 0.55 * (grain - 0.5) + 0.45 * (rough - 0.5));
    float ring = lichen * (1.0 - smoothstep(0.50, 0.66, round3.x));

    float up = 0.014 * rough + 0.0016 * grain - 0.0016 * pit - 0.014 * crack + 0.0010 * lichen;
    vec3 color = vec3(0.50 + 0.72 * rough) * (0.68 + 0.64 * grain);
    color *= mix(vec3(1.10, 1.00, 0.88), vec3(0.90, 1.00, 1.08), seamlessPatches(place, 5.0));
    color = mix(color, vec3(1.45, 1.62, 1.28) * (0.60 + 0.60 * grain), 0.40 * lichen + 0.20 * ring);
    color *= (1.0 - 0.30 * pit) * (1.0 - 0.80 * crack);
    outColor = vec4(sqrt(clamp(color / 3.0, 0.0, 1.0)), clamp(0.2 + up / 0.02, 0.0, 1.0));
    outHeight = up;
}

void main()
{
    if (stones)
    {
        paintStone(screen);
    }
    else
    {
        paintMoss(screen);
    }
}
