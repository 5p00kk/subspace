// Piles of stones and boulders. Joined after mountain_snow.glsl.

out vec4 outColor;

void main()
{
    if (local.y < cloudTop)
    {
        discard;  // the clouds hide it
    }
    Sight sight = sightOf();
    vec3 toSun = sight.toSun;
    vec3 direction = sight.direction;
    float away = sight.away;
    vec3 normal = normalize(localNormal);
    vec3 smoothNormal = normal;
    float pixel = max(length(dFdx(local)), length(dFdy(local)));

    float lit = dot(smoothNormal, toSun) > -0.1 ? moonShadow(sight.point, turnIntoSpace(sight.point, smoothNormal)) : 0.0;
    vec3 color = rockAt(local, normal, pixel);
    vec3 light = lightSurface(color, dot(normal, toSun), normal.y, lit, open, 0.0);
    // Light from the bright snow below.
    light += color * vec3(0.34, 0.38, 0.44) * (0.5 - 0.5 * normal.y) * open;

    // Snow lies on top of everything that is level enough.
    float snowy = smoothNormal.y + 0.30 * (quickNoise(local * 2.6) - 0.5) + 0.20 * (quickNoise(local * 11.0) - 0.5);
    snowy = smoothstep(0.62, 0.74, snowy);
    if (length(local.xz) < 1.1)
    {
        snowy *= 0.5 * smoothstep(0.45, 0.6, quickNoise(local * 5.0));  // the ring around the tree
    }
    if (snowy > 0.0)
    {
        vec2 slope = snowSlope(local.xz, pixel);
        vec3 soft = normalize(smoothNormal + 0.5 * vec3(-slope.x, 0.0, -slope.y));
        light = mix(light, snowLight(soft, toSun, -direction, lit, open, local.xz, pixel), snowy);
    }
    light = addClouds(light, local, 7.0, pixel, direction, toSun);
    outColor = vec4(toScreen(addAir(light, away, direction, toSun)), 1.0);
}
