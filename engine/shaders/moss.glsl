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
    breakLight = jungle ? breakAt(vec3(position.x, ground.x, position.y)) : breakLight;
    float detail = 1.0 - smoothstep(0.04, 0.40, max(pixel.x, pixel.y));  // too small to see far away
    const float e = 0.02;
    float here = mossLumps(position);
    vec2 slope = vec2(mossLumps(position + vec2(e, 0.0)), mossLumps(position + vec2(0.0, e))) - here;
    slope *= detail / e;

    // Stones lie where this is high. Moss grows over their edges.
    float stone = smoothstep(0.63, 0.68, mossNoise(position * 0.55 + 50.0) + 0.05 * (softNoise(position * 6.0) - 0.5));
    slope *= mix(1.0, 0.25, stone);
    vec3 normal = normalize(vec3(-ground.y - slope.x, 1.0, -ground.z - slope.y));

    float fine = 1.0 - smoothstep(0.003, 0.018, max(pixel.x, pixel.y));
    float grit = mix(0.5, 0.45 * softNoise(position * 24.0) + 0.55 * softNoise(position * 67.0), detail);
    float threads = softNoise(position * 190.0) * softNoise(position * mat2(0.8, 0.6, -0.6, 0.8) * 120.0);
    grit = mix(grit, grit * (0.45 + 2.2 * threads), 0.75 * fine * (1.0 - 0.6 * stone));
    vec3 color = mix(mossColor(position, grit), stoneColor(position, grit), stone);
    color *= 0.60 + 0.40 * smoothstep(0.07, 0.25, here);  // dark and wet in the dips
    if (!jungle)
    {
        return lightSurface(color, dot(normal, sun), normal.y, lit, open, 0.0);
    }

    // Rain water stands in the dips of the stones, and everything else is wet.
    float pool = stone * smoothstep(0.172, 0.150, here + 0.03 * (softNoise(position * 2.1) - 0.5));
    vec3 smoothed = normalize(mix(normal, vec3(-ground.y, 1.0, -ground.z), 0.97 * pool));
    color *= mix(1.0, 0.30, pool) * mix(1.0, 0.72, stone);
    vec3 toEye = normalize(breakEye - vec3(position.x, ground.x, position.y));
    vec3 mirrored = reflect(-toEye, smoothed);
    mirrored.y = abs(mirrored.y);
    float grazing = pow(1.0 - clamp(dot(toEye, smoothed), 0.0, 1.0), 5.0);
    float wet = mix(mix(0.10, 0.45, stone), 1.0, pool) * detail;
    vec3 light = lightSurface(color, dot(smoothed, sun), smoothed.y, lit, open, 0.0);
    vec3 around = 1.5 * skyLight(mirrored, vec3(0.0, 1.0, 0.0), sun);
    if (pool > 0.01)
    {
        around = mix(around, 1.7 * rainClouds(around / 1.5, mirrored, vec3(0.0, 1.0, 0.0), sun), pool);
    }
    light += wet * (mix(0.03, 0.14, pool) + 0.80 * grazing) * open * around;
    float glint = pow(max(dot(mirrored, sun), 0.0), mix(26.0, 420.0, pool)) * mix(0.10, 2.5, pool);
    return light + breakColor * breakLight * lit * wet * glint;
}
