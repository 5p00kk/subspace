// Snow and rock. Joined after moon_noise.glsl, space.glsl and mountain_air.glsl.

// Where a place is seen from, in the flat coordinates in which everything here is built and lit.
struct Sight
{
    vec4 point;
    vec3 toSun;
    vec3 direction;  // from us to there
    float away;      // in units
};

Sight sightOf()
{
    Sight sight;
    sight.point = ontoSpace(worldPosition);
    sight.toSun = turnIntoFlat(sight.point, directionToSun(sight.point));
    sight.direction = -turnIntoFlat(sight.point, directionTo(sight.point, eye));
    sight.away = unitsPerRadius * distanceBetween(eye, sight.point);
    flattenClouds(hyperbolic ? 1.0 : 0.0);
    return sight;
}

in vec3 local;
in vec3 localNormal;
in float open;

// Bumps of snow, drawn out by the wind. Returns the slope along x and z.
vec2 snowSlope(vec2 place, float pixel)
{
    const mat2 wind = mat2(0.86, -0.51, 0.51, 0.86);
    vec2 q = wind * place;
    vec2 slope = vec2(0.0);
    float size = 1.1;
    float tall = 0.060;
    for (int i = 0; i < 4; ++i)
    {
        vec2 scale = size * vec2(0.55, 1.7);
        if (pixel * scale.y > 1.0)
        {
            break;  // too small to see, and so are the next ones
        }
        vec2 steep = steepNoise(q * scale + 7.0 * float(i)).yz * scale;
        slope += tall * steep * (1.0 - smoothstep(0.25, 1.0, pixel * scale.y));
        q += 0.25 / size * steep.yx * 0.1;
        size *= 3.1;
        tall *= 0.27;
    }
    return slope * wind;
}

// Snow lets light in, and it comes out again a little farther on. Some of its crystals flash.
vec3 snowLight(vec3 normal, vec3 toSun, vec3 toEye, float lit, float sky, vec2 place, float pixel)
{
    const vec3 white = vec3(0.86, 0.87, 0.90);
    float facing = dot(normal, toSun);
    vec3 color = lightSurface(white, facing, normal.y, lit, sky, 0.0);
    float through = max((facing + 0.45) / 1.45, 0.0) - max(facing, 0.0);
    color += vec3(0.34, 0.46, 0.62) * through * (0.15 + 0.85 * lit) * 0.55;
    float grazing = pow(1.0 - max(dot(normal, toEye), 0.0), 4.0);
    color += 0.20 * grazing * sky * skyLight(reflect(-toEye, normal), vec3(0.0, 1.0, 0.0), toSun);

    float seen = 1.0 - smoothstep(0.004, 0.016, pixel);
    if (seen > 0.0)
    {
        vec2 cell = floor(place * 95.0);
        float chance = randomIn(cell);
        vec3 crystal = normalize(vec3(randomIn(cell + 11.0) - 0.5, 0.45, randomIn(cell + 23.0) - 0.5));
        float flash = pow(max(dot(crystal, normalize(toSun + toEye)), 0.0), 70.0) * step(0.86, chance);
        flash *= 1.0 - smoothstep(0.15, 0.45, length(fract(place * 95.0) - 0.5));
        color += seen * flash * (vec3(6.0, 5.8, 5.4) * (0.12 + 0.88 * lit));
    }
    return color;
}

// Dark stone in layers, and how its surface faces.
vec3 rockAt(vec3 place, inout vec3 normal, float pixel)
{
    vec4 big = steepNoise(place * 1.7);
    vec4 small = steepNoise(place * 6.3 + 3.0);
    vec4 tiny = steepNoise(place * 23.0);
    float near = 1.0 - smoothstep(0.02, 0.12, pixel);
    normal = normalize(normal - 0.42 * (big.yzw + 0.55 * small.yzw + 0.28 * near * tiny.yzw));
    float layers = quickNoise(vec3(place.x * 0.5, 5.0 * place.y + 1.5 * big.x, place.z * 0.5));
    vec3 color = mix(vec3(0.060, 0.050, 0.055), vec3(0.185, 0.150, 0.140), layers);
    color = mix(color, vec3(0.21, 0.13, 0.085), 0.35 * smoothstep(0.55, 0.8, small.x));
    return color * (0.60 + 0.80 * mix(0.5, tiny.x, near)) * (0.55 + 0.45 * smoothstep(0.25, 0.6, small.x));
}
