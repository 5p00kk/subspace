// The desert floor in flat and hyperbolic space. Joined after ground_color.glsl and space.glsl.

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

    // Let the floor dissolve into the haze before it ends.
    vec3 direction = normalize(cameraPosition.xyz);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, direction,
                    cameraUp, cameraSun);
    color = mix(color, skyLight(direction, cameraUp, cameraSun),
                smoothstep(0.4 * floorEdge, floorEdge, length(fromMiddle)));
    color += shafts(direction, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, cameraUp, cameraSun);
    outColor = vec4(toScreen(color), 1.0);
}
