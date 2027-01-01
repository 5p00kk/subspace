// Trees in flat and hyperbolic space. Joined after space.glsl.

in vec3 local;
in vec2 uv;
in vec3 localNormal;
in vec4 worldNormal;
in float lit;

uniform int tree;

out vec4 outColor;

void main()
{
    vec4 point = ontoSpace(worldPosition);
    vec4 toSun = directionToSun(point);
    vec4 toEye = directionTo(point, eye);
    vec4 normal = worldNormal / sqrt(max(product(worldNormal, worldNormal), 1e-12));

    float facingSun = product(normal, toSun);
    float sunBehind = -product(toSun, toEye);

    vec3 color = treeColor(tree, local, uv, facingSun, normalize(localNormal).y,
                           product(normal, toEye), sunBehind, cave ? lit * caveBeam(intoFlat(point)) : lit * moonShadow(point, toSun));
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius,
                    normalize(cameraPosition.xyz), cameraUp, cameraSun);
    if (onMoon && uv.x >= 9.0 && !isTerminal(uv))
    {
        // Gray dust lies on the bark.
        color = 0.62 * mix(vec3(dot(color, vec3(0.30, 0.55, 0.15))) * vec3(1.05, 1.0, 0.94), color, 0.42);
    }
    if (cave)
    {
        // Duller than outside, and dark like everything that is wet.
        color = 0.80 * mix(vec3(dot(color, vec3(0.25, 0.65, 0.10))), color, 0.72);
        color = caveAir(color, eye, directionTo(eye, point), unitsPerRadius * distanceBetween(eye, point));
    }
    curtainShine = curtainLight > 0.0 ? 1.5 * min(color, 1.0) * curtainGlow(intoFlat(point), normalize(turnIntoFlat(point, normal))) : vec3(0.0);
    if (isTerminal(uv) && round(uv.x) == 24.0)
    {
        curtainShine += outage * vec3(0.24, 0.035, 0.020) * (0.12 + cableLight);  // so that we find the cable again
    }
    outColor = vec4(toScreen(color), 1.0);
}
