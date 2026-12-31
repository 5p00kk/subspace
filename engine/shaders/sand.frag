
// The desert floor in flat and hyperbolic space. Joined after desert.glsl.

in vec2 tilePosition;
in vec2 fromMiddle;

uniform float floorEdge;

out vec4 outColor;

void main()
{
    vec4 point = ontoSpace(worldPosition);

    // Laying the sand out from the middle hides the tiles. In hyperbolic space there is
    // more ground far away than a flat texture has, so the ripples get wider there.
    vec2 place = fromMiddle;
    Sand sand = sandAt(place, dFdx(place), dFdy(place), groundAt(place).yz);
    vec3 color = drawGrid(sand.color, tilePosition, fwidth(tilePosition));

    // How high the sun stands depends on where we are in hyperbolic space. For the
    // ripples' shading its compass direction is close enough everywhere.
    vec4 toSun = directionToSun(point);
    float height = clamp(toSun.y, -1.0, 1.0);
    vec2 compass = normalize(sun.xz) * sqrt(1.0 - height * height);
    float facingSun = dot(sand.normal, vec3(compass.x, height, compass.y));

    float open = 1.0;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        vec4 local = treeFromWorld[tree] * point;
        float distance = length(local.xz / local.w) * unitsPerRadius / treePlace[tree].w;
        open *= 1.0 - 0.45 * exp(-0.8 * distance * distance) - 0.25 * exp(-12.0 * distance * distance);
    }

    float lit = sunlightOnFloor(place, dFdx(place), dFdy(place));
    if (ugly)
    {
        color = ashAt(place, fwidth(place), groundAt(place), vec3(compass.x, height, compass.y), lit, open);
        color = drawGrid(color, tilePosition, fwidth(tilePosition));
    }
    else if (jungle)
    {
        color = mossAt(place, fwidth(place), groundAt(place), vec3(compass.x, height, compass.y), lit, open);
        color = drawGrid(color, tilePosition, fwidth(tilePosition));
    }
    else if (dark)
    {
        // Fine gray dust, which the mold lights up from the side.
        vec3 dust = vec3(0.20, 0.20, 0.205) * (0.55 + 0.9 * dot(sand.color, vec3(0.33)));
        vec3 bumpy = normalize(sand.normal * vec3(0.6, 1.0, 0.6));
        color = lightSurface(dust, facingSun, 1.0, lit, open, 0.0) +
                1.5 * dust * moldLight * glowAt(vec3(place.x, 0.0, place.y), bumpy);
    }
    else
    {
        color = lightSurface(color, facingSun, 1.0, lit, open, 0.0);
    }

    // Let the floor dissolve into the haze before it ends.
    vec3 direction = normalize(cameraPosition.xyz);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, direction,
                    cameraUp, cameraSun);
    color = mix(color, skyLight(direction, cameraUp, cameraSun),
                smoothstep(0.4 * floorEdge, floorEdge, length(fromMiddle)));
    outColor = vec4(toScreen(color), 1.0);
}
