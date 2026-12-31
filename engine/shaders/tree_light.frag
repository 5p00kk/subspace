
// Works out once how much sunlight reaches every corner of a tree's triangles. Each
// pixel stands for one corner. Joined after desert.glsl.

uniform int tree;
uniform int firstCorner;  // of the tree's model, in treeTriangles
uniform int firstRow;     // where this tree's part of the picture starts
uniform int rowLength;
uniform mat4 model;       // place of the tree -> world
uniform vec3 sunDirection;

out vec4 outLight;

vec3 cornerAt(int index)
{
    return texelFetch(treeTriangles, 2 * index).xyz;
}

void main()
{
    int index = firstCorner + (int(gl_FragCoord.y) - firstRow) * rowLength + int(gl_FragCoord.x);
    if (2 * index >= textureSize(treeTriangles))
    {
        discard;  // the last row is not completely full
    }

    // Look from slightly inside the triangle, not from its very edge.
    int first = index - index % 3;
    vec3 middle = (cornerAt(first) + cornerAt(first + 1) + cornerAt(first + 2)) / 3.0;
    vec3 local = mix(cornerAt(index), middle, 0.15);
    vec3 position = treePlace[tree].w * turnFromTree(tree, local) / unitsPerRadius;
    vec4 point = ontoSpace(model * vec4(position, 1.0));

    const int rays = 12;
    float lit = 0.0;
    for (int i = 0; i < rays; ++i)
    {
        float angle = 2.39996 * float(i);
        vec2 spot = sqrt((float(i) + 0.5) / float(rays)) * vec2(cos(angle), sin(angle));
        vec4 toward = vec4(aimAtSun(sunDirection, spot), hyperbolic ? 1.0 : 0.0);
        vec4 direction = hyperbolic ? directionTo(point, toward) : toward;

        // Start a little towards the sun, so a surface does not shadow itself.
        lit += sunlightAt(ontoSpace(point + 0.03 / unitsPerRadius * direction), toward);
    }
    outLight = vec4(lit / float(rays));
}
