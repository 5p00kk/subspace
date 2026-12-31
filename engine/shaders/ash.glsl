// The ground of the ugly look: dry ash and cracked mud. Joined after sand.glsl.

float ashLumps(vec2 position)
{
    return 0.17 * softNoise(position * 0.85) + 0.045 * softNoise(position * 2.6 + 3.0) +
           0.012 * softNoise(position * 8.5);
}

// The finished colour. "sun" is a unit vector with y up, and "pixel" is the pixel's
// size on the ground.
vec3 ashAt(vec2 position, vec2 pixel, vec3 ground, vec3 sun, float lit, float open)
{
    float detail = 1.0 - smoothstep(0.05, 0.45, max(pixel.x, pixel.y));  // too small to see far away
    const float e = 0.03;
    float here = ashLumps(position);
    vec2 slope = vec2(ashLumps(position + vec2(e, 0.0)), ashLumps(position + vec2(0.0, e))) - here;
    slope *= detail / e;
    vec3 normal = normalize(vec3(-ground.y - slope.x, 1.0, -ground.z - slope.y));

    float grit = mix(0.5, 0.5 * softNoise(position * 9.0) + 0.5 * softNoise(position * 31.0), detail);
    vec3 color = mix(vec3(0.120, 0.108, 0.102), vec3(0.052, 0.045, 0.043), smoothstep(0.06, 0.19, here));
    color *= 0.55 + 0.9 * grit;
    return lightSurface(color, dot(normal, sun), normal.y, lit, open, 0.0);
}
