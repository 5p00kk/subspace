
// What sand and trees have in common in flat and hyperbolic space. Points,
// directions and the dot product are the ones from geometry.hpp; in hyperbolic space
// w counts negatively. Joined after trees.glsl.

in vec4 worldPosition;
in vec4 cameraPosition;

uniform bool hyperbolic;
uniform float unitsPerRadius;  // 1 in flat space
uniform vec4 eye;
uniform vec4 sun;              // a direction, or a point at infinity in hyperbolic space
uniform vec3 cameraUp;
uniform vec3 cameraSun;
uniform mat4 treeFromWorld[MAX_TREES];  // world -> place of the tree

float product(vec4 a, vec4 b)
{
    return dot(a.xyz, b.xyz) - (hyperbolic ? a.w * b.w : 0.0);
}

// Points between the corners fall slightly inside the hyperboloid; put them back.
vec4 ontoSpace(vec4 point)
{
    return point / (hyperbolic ? sqrt(max(-product(point, point), 1e-12)) : point.w);
}

// The unit direction at "from" along the straight line towards "to".
vec4 directionTo(vec4 from, vec4 to)
{
    vec4 direction = hyperbolic ? to + product(from, to) * from : to - from;
    return direction / sqrt(max(product(direction, direction), 1e-12));
}

vec4 directionToSun(vec4 point)
{
    return hyperbolic ? directionTo(point, sun) : sun;
}

// 1 if "toward", a part of the sun, can be seen from here, 0 if a tree is in the way.
// Slow, so it only runs at start-up.
float sunlightAt(vec4 point, vec4 toward)
{
    for (int tree = 0; tree < treeCount; ++tree)
    {
        vec4 from = treeFromWorld[tree] * point;
        vec4 to = treeFromWorld[tree] * toward;
        float size = unitsPerRadius / treePlace[tree].w;

        // Dividing by w makes the line to the sun straight. In hyperbolic space it
        // ends at the edge of the ball that holds the whole space.
        vec3 start = turnToTree(tree, from.xyz / from.w) * size;
        vec3 move = hyperbolic ? turnToTree(tree, to.xyz / to.w) * size - start
                               : turnToTree(tree, to.xyz) * size * 60.0;
        float nearest = 1.0;
        TreeHit hit;
        if (searchTree(tree, start, move, true, nearest, hit))
        {
            return 0.0;
        }
    }
    return 1.0;
}
