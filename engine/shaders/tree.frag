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

    breakLight = jungle ? breakAt(intoFlat(point)) : 0.0;
    vec3 color = treeColor(tree, local, uv, facingSun, normalize(localNormal).y,
                           product(normal, toEye), sunBehind, lit * moonShadow(point, toSun));
    vec3 clear = color;
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius,
                    normalize(cameraPosition.xyz), cameraUp, cameraSun);
    color += shafts(normalize(cameraPosition.xyz), length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, cameraUp, cameraSun);
    color = isTerminal(uv) && uv.x >= 29.5 ? mix(color, clear, screenAlone) : color;  // no mist before the black screen
    if (onMoon && uv.x >= 9.0 && !isTerminal(uv))
    {
        // Gray dust lies on the bark.
        color = 0.62 * mix(vec3(dot(color, vec3(0.30, 0.55, 0.15))) * vec3(1.05, 1.0, 0.94), color, 0.42);
    }
    outColor = vec4(toScreen(color), 1.0);
}
