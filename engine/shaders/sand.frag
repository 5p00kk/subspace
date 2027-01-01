// The desert floor in flat and hyperbolic space. Joined after ground_color.glsl and space.glsl.

in vec2 tilePosition;
in vec2 fromMiddle;

uniform float floorEdge;

out vec4 outColor;

// Wet rock and dirt, with puddles in the dips.
vec3 caveFloor(vec3 p, vec4 point, float away, float lit, float open)
{
    vec3 direction = -turnIntoFlat(point, directionTo(point, eye));
    vec3 ground = groundAt(p.xz);
    vec3 smoothed = normalize(vec3(-ground.y, 1.0, -ground.z));
    float bumps = 0.55 * caveNoise(0.8 * p.xz + 20.0) + 0.30 * caveNoise(2.3 * p.xz) + 0.15 * caveNoise(7.0 * p.xz);
    float hill = 0.35 * exp(-0.25 * dot(p.xz, p.xz));
    float puddle = smoothstep(0.500, 0.475, bumps + hill);
    float shore = smoothstep(0.60, 0.49, bumps + hill);  // darker, because it is soaked
    vec3 normal = roughen(smoothed, vec3(p.x, 0.6 * bumps, p.z), 0.17 * exp(-0.06 * away) * (1.0 - puddle));
    vec3 color = 1.15 * caveRockColor(vec3(p.x, 3.0 * bumps, p.z));

    // Pebbles and dirt, and a little moss near the plant.
    float grit = 0.35 * caveNoise(23.0 * p.xz) + 0.35 * caveNoise(61.0 * p.xz) + 0.30 * caveNoise(143.0 * p.xz);
    color *= mix(1.0, 0.2 + 1.6 * grit, exp(-0.10 * away));
    vec2 beside = p.xz - vec2(0.3, 0.6);
    float moss = exp(-0.10 * dot(beside, beside)) * smoothstep(0.50, 0.68, 0.6 * caveNoise(1.5 * p.xz + 3.0) + 0.4 * caveNoise(5.0 * p.xz));
    moss *= 1.0 - puddle;
    color = mix(color, mossColor(p.xz, grit), 0.85 * moss);
    color *= mix(1.0, 0.55, shore) * mix(1.0, 0.30, puddle);
    vec3 light = caveLight(color, p, normal, lit, open);

    // Ripples from drops that fall into the water.
    vec2 ripple = 0.010 * vec2(caveNoise(7.0 * p.xz + 0.7 * lookTime) - 0.5, caveNoise(7.0 * p.xz + 30.0 - 0.6 * lookTime) - 0.5);
    vec3 surface = normalize(vec3(ripple.x, 1.0, ripple.y));
    float share = 0.03 + 0.97 * pow(1.0 - max(dot(surface, -direction), 0.0), 5.0);
    vec3 water = vec3(0.0);
    if (puddle > 0.01)
    {
        // Still water shows the hole and the rays of light once more.
        vec3 bounced = reflect(direction, surface);
        water = (0.04 + share) * caveAir(2.0 * caveMirror(p, bounced, 0.0), point, turnIntoSpace(point, bounced), 25.0);
    }
    return light + mix(wetShine(p, normal, direction, lit, (0.35 + 0.65 * shore) * (1.0 - 0.7 * moss)), water, puddle);
}

void main()
{
    vec4 point = ontoSpace(worldPosition);

    // Laying the sand out from the middle hides the tiles. In hyperbolic space there is
    // more ground far away than a flat texture has, so the ripples get wider there.
    vec2 place = fromMiddle;
    Sand sand = sandAt(place, dFdx(place), dFdy(place), groundAt(place).yz);

    // How high the sun stands depends on where we are in hyperbolic space. For the
    // ripples' shading its compass direction is close enough everywhere.
    vec4 toSun = directionToSun(point);
    float height = clamp(toSun.y, -1.0, 1.0);
    vec2 compass = normalize(sun.xz) * sqrt(1.0 - height * height);

    float open = 1.0;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        vec4 local = treeFromWorld[tree] * point;
        float distance = length(local.xz / local.w) * unitsPerRadius / treePlace[tree].w;
        open *= mix(1.0, openBeside(distance), treeShown[tree]);
    }

    float lit = sunlightOnFloor(place, dFdx(place), dFdy(place));
    vec3 color = groundColor(sand, place, fwidth(place), tilePosition, fwidth(tilePosition),
                             vec3(compass.x, height, compass.y), lit, open);

    curtainShine = 2.0 * min(color, 0.5) * curtainGlow(vec3(place.x, groundAt(place).x, place.y), vec3(0.0, 1.0, 0.0));
    if (cave)
    {
        float away = unitsPerRadius * distanceBetween(eye, point);
        color = caveFloor(vec3(place.x, groundAt(place).x, place.y), point, away, lit, open);
        outColor = vec4(toScreen(caveAir(color, eye, directionTo(eye, point), away)), 1.0);
        return;
    }

    // Let the floor dissolve into the haze before it ends.
    vec3 direction = normalize(cameraPosition.xyz);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, direction,
                    cameraUp, cameraSun);
    color = mix(color, skyLight(direction, cameraUp, cameraSun),
                smoothstep(0.4 * floorEdge, floorEdge, length(fromMiddle)));
    outColor = vec4(toScreen(color), 1.0);
}
