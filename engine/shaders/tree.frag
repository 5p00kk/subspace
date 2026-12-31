
// Trees in flat and hyperbolic space. Joined after desert.glsl.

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
                           product(normal, toEye), sunBehind, lit);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius,
                    normalize(cameraPosition.xyz), cameraUp, cameraSun);
    outColor = vec4(toScreen(color), 1.0);
}
