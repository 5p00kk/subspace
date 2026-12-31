// The ground of the jungle look: wet moss with flat stones in it. Joined after sand.glsl.

float mossNoise(vec2 position)
{
    return 0.55 * softNoise(position) + 0.30 * softNoise(position * 2.3 + 7.0) + 0.15 * softNoise(position * 5.1 + 3.0);
}

// Soft cushions with fine tufts on them.
float mossLumps(vec2 position)
{
    return 0.22 * softNoise(position * 1.3) + 0.085 * softNoise(position * 3.7 + 5.0) +
           0.022 * softNoise(position * 11.0) + 0.008 * softNoise(position * 34.0);
}

// From dark green to a light, grayish green. "grit" is fine noise from 0 to 1.
vec3 mossColor(vec2 position, float grit)
{
    vec3 color = mix(vec3(0.024, 0.041, 0.018), vec3(0.078, 0.108, 0.042), smoothstep(0.30, 0.70, mossNoise(position * 0.9)));
    color = mix(color, vec3(0.170, 0.195, 0.145), 0.75 * smoothstep(0.52, 0.75, mossNoise(position * 0.37 + 19.0)));
    return color * (0.45 + 1.1 * grit);
}

vec3 stoneColor(vec2 position, float grit)
{
    vec3 color = mix(vec3(0.075, 0.081, 0.078), vec3(0.200, 0.208, 0.196), mossNoise(position * 1.9 + 31.0));
    return color * (0.65 + 0.7 * grit);
}

// The finished colour. See ashAt() for what the arguments mean.
vec3 mossAt(vec2 position, vec2 pixel, vec3 ground, vec3 sun, float lit, float open)
{
    float detail = 1.0 - smoothstep(0.04, 0.40, max(pixel.x, pixel.y));  // too small to see far away
    const float e = 0.02;
    float here = mossLumps(position);
    vec2 slope = vec2(mossLumps(position + vec2(e, 0.0)), mossLumps(position + vec2(0.0, e))) - here;
    slope *= detail / e;

    // Stones lie where this is high. Moss grows over their edges.
    float stone = smoothstep(0.63, 0.68, mossNoise(position * 0.55 + 50.0) + 0.05 * (softNoise(position * 6.0) - 0.5));
    slope *= mix(1.0, 0.25, stone);
    vec3 normal = normalize(vec3(-ground.y - slope.x, 1.0, -ground.z - slope.y));

    float grit = mix(0.5, 0.45 * softNoise(position * 24.0) + 0.55 * softNoise(position * 67.0), detail);
    vec3 color = mix(mossColor(position, grit), stoneColor(position, grit), stone);
    color *= 0.60 + 0.40 * smoothstep(0.07, 0.25, here);  // dark and wet in the dips
    return lightSurface(color, dot(normal, sun), normal.y, lit, open, 0.0);
}
