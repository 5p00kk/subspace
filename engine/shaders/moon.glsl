// The ground of the moon look: dirty gray soil, broken by stones of all sizes. Joined after sand.glsl and
// moon_noise.glsl.

// Churned soil: clods on clods, down to the size of a pixel. Returns from 0 in the dips to 1, and
// how steep it is.
vec3 soilAt(vec2 position, float pixel)
{
    vec3 soil = vec3(0.0);
    float size = 0.50;  // of the clods, in units
    float weight = 0.40;
    mat2 turn = mat2(1.0);
    for (int i = 0; i < 6; ++i)
    {
        float seen = 1.0 - smoothstep(0.25, 0.70, pixel / size);
        if (seen <= 0.0)
        {
            soil.x += weight * 0.5;
        }
        else
        {
            vec3 clod = steepNoise(position * turn / size + 17.0 * float(i));
            soil.x += weight * mix(0.5, clod.x, seen);
            soil.yz += seen * (i < 2 ? 0.060 : 0.125) * (turn * clod.yz);
        }
        turn = turn * mat2(0.80, 0.60, -0.60, 0.80);
        size *= 0.46;
        weight *= 0.62;
    }
    return soil;
}

// How steep the ground is in worn craters. Every cell of a grid has at most one.
vec2 smallCraters(vec2 position, float size, float pixel)
{
    float detail = 1.0 - smoothstep(0.06, 0.20, pixel / size);  // too small to see far away
    vec2 cell = floor(position / size);
    if (detail <= 0.0 || randomIn(cell + 3.0) < 0.45)
    {
        return vec2(0.0);
    }
    float radius = mix(0.06, 0.25, pow(randomIn(cell + 17.0), 2.0));
    vec2 middle = mix(vec2(0.38), vec2(0.62), vec2(randomIn(cell + 29.0), randomIn(cell + 41.0)));
    vec2 away = position / size - cell - middle;
    float distance = length(away);
    float r = distance / radius;
    float inside = 0.85 * r * (1.0 - smoothstep(0.55, 1.10, r));
    float outside = 0.28 * smoothstep(0.85, 1.15, r) * (1.0 - smoothstep(1.10, 1.50, r));
    float age = mix(0.20, 1.0, pow(randomIn(cell + 53.0), 1.5));
    return detail * age * (inside - outside) * away / max(distance, 1e-4);
}

// The finished colour. See ashAt() for what the arguments mean.
vec3 moonAt(vec2 position, vec2 pixel, vec3 ground, vec3 sun, float lit, float open)
{
    float size = max(pixel.x, pixel.y);
    float near = 1.0 - smoothstep(0.01, 0.08, size);

    // Nothing here is round: push everything around a little.
    vec2 pushed = position + 0.30 * (vec2(quickNoise(1.7 * position), quickNoise(1.7 * position + 40.0)) - 0.5) +
                  0.09 * (vec2(quickNoise(6.0 * position + 9.0), quickNoise(6.0 * position + 70.0)) - 0.5);

    // Each grid is turned differently, so that they do not show.
    vec2 slope = vec2(0.0);
    float cells = 2.3;
    mat2 turn = mat2(1.0);
    for (int i = 0; i < 3; ++i)
    {
        slope += turn * smallCraters(pushed * turn + 11.0 * float(i), cells, size);
        turn = turn * mat2(0.80, 0.60, -0.60, 0.80);
        cells *= 0.45;
    }

    vec3 soil = soilAt(position, size);
    slope += mix(0.5, 1.5, quickNoise(0.45 * position + 80.0)) * soil.yz;
    vec4 grains = texture(sandGrains, position / 1.1);
    slope += 0.9 * near * (grains.rg - 0.5);

    vec3 normal = normalize(vec3(-ground.y - slope.x, 1.0, -ground.z - slope.y));

    // Old lava, dust and dirt. Dark stains gather in the creases.
    float patches = 0.5 * quickNoise(0.13 * position + 7.0) + 0.3 * quickNoise(0.6 * position + 31.0) + 0.2 * quickNoise(2.9 * position + 3.0);
    vec3 color = mix(vec3(0.060, 0.059, 0.060), vec3(0.215, 0.206, 0.194), smoothstep(0.28, 0.72, patches));
    float stain = smoothstep(0.48, 0.72, 0.6 * quickNoise(1.3 * position + 90.0) + 0.4 * quickNoise(7.0 * position + 50.0));
    color *= 1.0 - 0.45 * stain;
    color *= mix(1.0, 0.30 + 1.35 * grains.b, near);
    color *= mix(1.0, 0.55 + 0.60 * smoothstep(0.25, 0.65, soil.x), near);

    // The planet of mold is a second, weak lamp.
    vec3 planet = towardPlanet(vec3(0.0, 1.0, 0.0), sun);
    vec3 light = lightSurface(color, dot(normal, sun), normal.y, lit, open, 0.0);
    return light + color * vec3(0.120, 0.098, 0.175) * open * max(dot(normal, planet), 0.0);
}
