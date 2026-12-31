// What threads and berries have in common. Joined after look.glsl and trees.glsl.

uniform vec4 eye;

// The parts of the mold behind its middle are dimmer, so that you can tell the depth.
float nearness(int tree, vec3 cameraPlace)
{
    if (tree < 0)
    {
        return 0.62;  // our own hands
    }
    return depthInTree(tree, length(cameraPlace), eye.xyz);
}

// "bright" is how much light it gives off.
vec3 moldColor(int tree, float bright, vec3 worldPlace, vec3 cameraPlace)
{
    if (tree < 0)
    {
        return moldLight * bright * nearness(tree, cameraPlace);
    }

    // Deep inside the crown it is dimmer too.
    vec3 crown = treePlace[tree].xyz + treePlace[tree].w * turnFromTree(tree, treeCrown[tree].xyz);
    float inside = length(worldPlace - crown) / (treePlace[tree].w * treeCrown[tree].w);
    return moldLight * bright * nearness(tree, cameraPlace) * mix(0.45, 1.15, smoothstep(0.15, 0.95, inside));
}
