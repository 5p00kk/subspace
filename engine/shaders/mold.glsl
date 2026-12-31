
// What threads and berries have in common. Joined after look.glsl and trees.glsl.

uniform vec4 eye;

// Smooth noise in three dimensions, from 0 to 1.
float moldHash(vec3 cell)
{
    cell = fract(cell * vec3(0.1031, 0.1137, 0.0973));
    cell += dot(cell, cell.yzx + 33.33);
    return fract((cell.x + cell.y) * cell.z);
}

float moldNoise(vec3 position)
{
    vec3 cell = floor(position);
    vec3 part = fract(position);
    part = part * part * (3.0 - 2.0 * part);
    vec2 e = vec2(0.0, 1.0);
    vec4 low = vec4(moldHash(cell), moldHash(cell + e.yxx), moldHash(cell + e.xyx), moldHash(cell + e.yyx));
    vec4 high = vec4(moldHash(cell + e.xxy), moldHash(cell + e.yxy), moldHash(cell + e.xyy), moldHash(cell + e.yyy));
    vec4 both = mix(low, high, part.z);
    return mix(mix(both.x, both.y, part.x), mix(both.z, both.w, part.x), part.y);
}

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
