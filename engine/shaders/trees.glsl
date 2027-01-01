// Trees made of real triangles, and rays that find them. Joined after look and
// sand.glsl, whose grain bumps serve as bark.
// See tree_model.hpp for the layout of the data.

#define MAX_TREES 16   // must match nature.cpp

uniform samplerBuffer treeTriangles;  // 6 entries per triangle: (position, v), (normal, u)
uniform samplerBuffer treeEdges;      // 3 entries per triangle: a corner, and the way to the other two
uniform usamplerBuffer treeNodes;     // 4 entries per pair of nodes, see NodePair in nature.cpp

uniform int treeCount;
uniform vec4 treePlace[MAX_TREES];      // foot of the trunk, and size
uniform vec4 treeCrown[MAX_TREES];      // centre and radius, in the tree's own frame
uniform vec3 treeLeafColor[MAX_TREES];
uniform vec2 treeTurn[MAX_TREES];       // cosine and sine of the angle it is turned by
uniform vec3 treeLow[MAX_TREES];        // box around it, in its own frame
uniform vec3 treeHigh[MAX_TREES];
uniform int treeRoot[MAX_TREES];        // packed like the nodes
uniform float treeShown[MAX_TREES];     // 0 if it is hidden below the ground, or 1
uniform float treeGlow[MAX_TREES];      // how much light mold gives off in the dark, or 0

const vec3 moldLight = vec3(0.90, 0.95, 0.93);

// Sunlight on every corner of every tree, made by tree_light.frag. Corner i of
// treeTriangles is entry treeFirstLight + i.
uniform samplerBuffer treeLight;
uniform int treeFirstLight[MAX_TREES];

vec3 turnToTree(int tree, vec3 v)
{
    float c = treeTurn[tree].x;
    float s = treeTurn[tree].y;
    return vec3(c * v.x - s * v.z, v.y, s * v.x + c * v.z);
}

vec3 turnFromTree(int tree, vec3 v)
{
    float c = treeTurn[tree].x;
    float s = treeTurn[tree].y;
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

vec3 toTree(int tree, vec3 position)
{
    return turnToTree(tree, position - treePlace[tree].xyz) / treePlace[tree].w;
}

// How much the light of all mold brightens a surface here, in the dark look.
float glowAt(vec3 position, vec3 normal)
{
    float light = 0.0;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        // Light comes from the crown, and a little from the foot.
        vec3 crown = treePlace[tree].xyz + treePlace[tree].w * turnFromTree(tree, treeCrown[tree].xyz);
        vec3 way = crown - position;
        float square = dot(way, way);
        float size = treePlace[tree].w * treeCrown[tree].w;
        light += treeGlow[tree] * max(dot(normal, way) / sqrt(square) + 0.15, 0.0) / (0.8 * size * size + square);
        vec3 low = treePlace[tree].xyz + vec3(0.0, 0.35, 0.0) - position;
        float near = dot(low, low);
        light += 0.07 * treeGlow[tree] * max(dot(normal, low) / sqrt(near) + 0.1, 0.0) / (0.08 + near);
    }
    return light;
}

// 1 for the front of a plant, less towards its back. "distance" is from the eye.
float depthInTree(int tree, float distance, vec3 breakEye)
{
    vec3 crown = treePlace[tree].xyz + treePlace[tree].w * turnFromTree(tree, treeCrown[tree].xyz);
    float size = treePlace[tree].w * treeCrown[tree].w;
    float behind = (distance - length(crown - breakEye)) / size;
    return mix(1.35, 0.20, smoothstep(-0.9, 1.0, behind));
}

// Where a line enters a box, as a multiple of "move", or a huge number if it misses.
float enterBox(vec3 low, vec3 high, vec3 from, vec3 inverseMove, float nearest)
{
    vec3 a = (low - from) * inverseMove;
    vec3 b = (high - from) * inverseMove;
    vec3 near = min(a, b);
    vec3 far = max(a, b);
    float first = max(max(near.x, near.y), max(near.z, 0.0));
    float last = min(min(far.x, far.y), min(far.z, nearest));
    return first <= last ? first : 1e30;
}

vec3 invert(vec3 move)
{
    return 1.0 / mix(move, vec3(1e-9), lessThan(abs(move), vec3(1e-9)));
}

struct TreeHit
{
    int tree;      // -1 for none
    int triangle;
    vec2 weights;  // how close the hit is to the second and third corner
};

// Searches one tree, in its own frame, for the first triangle between "from" and
// "from + nearest * move". With "anyHit" it stops at the first one it happens on.
bool searchTree(int tree, vec3 from, vec3 move, bool anyHit, inout float nearest, inout TreeHit hit)
{
    if (enterBox(treeLow[tree], treeHigh[tree], from, invert(move), nearest) > 1e29)
    {
        return false;
    }

    // Boxes are stored as whole numbers from 0 to 65535 across the tree. Measuring the
    // ray in those as well is cheaper than converting every box.
    vec3 scale = 65535.0 / (treeHigh[tree] - treeLow[tree]);
    vec3 start = (from - treeLow[tree]) * scale;
    vec3 inverseMove = invert(move * scale);

    int waiting[32];
    int count = 0;
    int node = treeRoot[tree];
    bool found = false;
    for (int guard = 0; guard < 600; ++guard)
    {
        if ((node & 3) == 0)
        {
            // Look into the closer of the two boxes first and remember the other.
            uvec4 one = texelFetch(treeNodes, node);
            uvec4 two = texelFetch(treeNodes, node + 1);
            uvec4 three = texelFetch(treeNodes, node + 2);
            uvec4 inside = texelFetch(treeNodes, node + 3);
            float a = enterBox(vec3(one.xyz), vec3(one.w, two.xy), start, inverseMove, nearest);
            float b = enterBox(vec3(two.zw, three.x), vec3(three.yzw), start, inverseMove, nearest);
            if (min(a, b) < 1e29)
            {
                int nodeA = int(inside.x | (inside.y << 16));
                int nodeB = int(inside.z | (inside.w << 16));
                if (max(a, b) < 1e29 && count < 32)
                {
                    waiting[count++] = a <= b ? nodeB : nodeA;
                }
                node = a <= b ? nodeA : nodeB;
                continue;
            }
        }
        int first = node >> 2;
        int end = first + (node & 3);
        for (int i = first; i < end; ++i)
        {
            // Moeller-Trumbore: solve for the hit point in terms of the corners.
            vec3 corner = texelFetch(treeEdges, 3 * i).xyz;
            vec3 edge1 = texelFetch(treeEdges, 3 * i + 1).xyz;
            vec3 edge2 = texelFetch(treeEdges, 3 * i + 2).xyz;
            vec3 p = cross(move, edge2);
            float scale = 1.0 / dot(edge1, p);
            vec3 offset = from - corner;
            vec3 q = cross(offset, edge1);
            vec2 weights = scale * vec2(dot(offset, p), dot(move, q));
            float t = scale * dot(edge2, q);
            if (weights.x >= 0.0 && weights.y >= 0.0 && weights.x + weights.y <= 1.0 && t > 0.0 &&
                t < nearest)
            {
                nearest = t;
                found = true;
                hit = TreeHit(tree, i, weights);
                if (anyHit)
                {
                    return true;
                }
            }
        }
        if (count == 0)
        {
            break;
        }
        node = waiting[--count];
    }
    return found;
}

// Which trees the segment comes near: bit i stands for tree i.
int nearTrees(vec3 from, vec3 to)
{
    int near = 0;
    vec3 move = to - from;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        // Most trees are ruled out by a circle around them, seen from above.
        vec2 apart = treePlace[tree].xz - from.xz;
        float part = clamp(dot(apart, move.xz) / max(dot(move.xz, move.xz), 1e-9), 0.0, 1.0);
        vec2 passing = apart - part * move.xz;
        vec2 widest = max(abs(treeLow[tree].xz), abs(treeHigh[tree].xz)) + 0.15;
        if (dot(passing, passing) > dot(widest, widest) * treePlace[tree].w * treePlace[tree].w)
        {
            continue;
        }
        vec3 start = toTree(tree, from);
        vec3 inverseMove = invert(turnToTree(tree, move) / treePlace[tree].w);
        // A little margin, because the real ray bends away from this straight line.
        if (enterBox(treeLow[tree] - 0.15, treeHigh[tree] + 0.15, start, inverseMove, 1.0) < 1e29)
        {
            near |= 1 << tree;
        }
    }
    return near;
}

struct TreeSurface
{
    vec3 local;     // position in the tree's own frame
    vec3 normal;    // in the tree's own frame
    vec2 uv;
    float lit;      // how much of the sun reaches it
};

TreeSurface treeSurfaceAt(TreeHit hit)
{
    vec4 a = texelFetch(treeTriangles, 6 * hit.triangle);
    vec4 b = texelFetch(treeTriangles, 6 * hit.triangle + 2);
    vec4 c = texelFetch(treeTriangles, 6 * hit.triangle + 4);
    vec4 na = texelFetch(treeTriangles, 6 * hit.triangle + 1);
    vec4 nb = texelFetch(treeTriangles, 6 * hit.triangle + 3);
    vec4 nc = texelFetch(treeTriangles, 6 * hit.triangle + 5);
    vec3 weights = vec3(1.0 - hit.weights.x - hit.weights.y, hit.weights);
    vec4 position = weights.x * a + weights.y * b + weights.z * c;
    vec4 normal = weights.x * na + weights.y * nb + weights.z * nc;

    int corner = treeFirstLight[hit.tree] + 3 * hit.triangle;
    vec3 lit = vec3(texelFetch(treeLight, corner).r, texelFetch(treeLight, corner + 1).r,
                    texelFetch(treeLight, corner + 2).r);
    return TreeSurface(position.xyz, normalize(normal.xyz), vec2(normal.w, position.w), dot(weights, lit));
}

// Colour and light of a point on a tree. "facingSun", "facingUp" and "sunBehind" are
// cosines; "sunBehind" says how directly we look through a leaf into the sun.
// This is the ugly version: dead, dry and nearly colourless.
vec3 gloomyTreeColor(int tree, vec3 local, vec2 uv, float facingSun, float facingUp, float facingEye,
                     float sunBehind, float lit, float open)
{
    float rim = pow(1.0 - clamp(abs(facingEye), 0.0, 1.0), 4.0);
    vec3 edge = vec3(0.026, 0.017, 0.017) * rim * open;  // the mist glows around the outlines

    if (uv.x >= 9.0)
    {
        vec2 place = vec2((uv.x - 10.0) * 0.35, uv.y * 0.12);
        float rough = textureLod(sandGrains, place, 1.0).a;
        vec3 color = mix(vec3(0.010, 0.0095, 0.010), vec3(0.090, 0.084, 0.080), smoothstep(0.25, 0.75, rough));
        return lightSurface(color, facingSun, facingUp, lit, open, 0.0) + 0.4 * edge;
    }

    float number = round(uv.y / 4.0);
    float across = uv.y - 4.0 * number;
    float shade = fract(number * 0.618);
    vec3 color = treeLeafColor[tree] * (0.55 + 0.8 * shade);
    color = mix(color, vec3(0.012, 0.011, 0.011), 0.70 * step(0.7, fract(number * 0.377)));  // rotten ones
    color *= 1.0 - 0.45 * (1.0 - smoothstep(0.05, 0.16, abs(across)));  // a dark vein
    vec3 light = lightSurface(color, abs(facingSun), facingUp, lit * (facingSun > 0.0 ? 1.0 : 0.45), open,
                              0.0);
    float through = lit * pow(max(sunBehind, 0.0), 3.0);
    return light + color * vec3(1.3, 0.35, 0.25) * through + 0.5 * edge;
}

// How much snow lies on a twig.
float snowOn(vec3 local, float facingUp)
{
    return smoothstep(0.62, 0.90, facingUp + 0.5 * (softNoise(local * 7.0) - 0.5));
}

// The same for either look. "facingEye" is a cosine as well.
vec3 treeColor(int tree, vec3 local, vec2 uv, float facingSun, float facingUp, float facingEye,
               float sunBehind, float lit)
{
    vec2 wide = fwidth(uv);
    if (isTerminal(uv))
    {
        return terminalColor(local, uv, wide, facingSun, facingUp, facingEye, lit);
    }

    // Deep inside the crown little sky light arrives.
    float depth = length(local - treeCrown[tree].xyz) / treeCrown[tree].w;
    float open = mix(0.25, 1.0, smoothstep(0.25, 1.05, depth));

    if (ugly)
    {
        return gloomyTreeColor(tree, local, uv, facingSun, facingUp, facingEye, sunBehind, lit, open);
    }

    if (uv.x >= 9.0)
    {
        // Bark: bumps stretched along the branch.
        vec2 place = vec2((uv.x - 10.0) * 0.35, uv.y * 0.12);
        float rough = textureLod(sandGrains, place, 1.0).a;
        vec3 color = mix(vec3(0.045, 0.028, 0.020), vec3(0.20, 0.135, 0.095), smoothstep(0.25, 0.75, rough));
        open *= 1.0 - 0.4 * exp(-4.0 * max(local.y, 0.0));
        if (onMountain)
        {
            color = mix(color, vec3(0.80, 0.82, 0.86), snowOn(local, facingUp));
        }
        return lightSurface(color, facingSun, facingUp, lit, open, 0.0);
    }

    float number = round(uv.y / 4.0);
    float across = uv.y - 4.0 * number;
    float shade = fract(number * 0.618);
    vec3 color = treeLeafColor[tree] * (0.65 + 0.7 * shade);
    color = mix(color, color.grr * vec3(1.0, 0.9, 0.2), 0.25 * fract(number * 0.377));

    // A pale rib down the middle.
    color *= 1.0 + 0.5 * (1.0 - smoothstep(0.04, 0.14, abs(across)));

    float shine = 0.0;
    if (onMountain)
    {
        color = vec3(0.95, 0.94, 0.96) * (0.88 + 0.12 * shade) * (1.0 - 0.10 * (1.0 - smoothstep(0.04, 0.14, abs(across))));  // all white
    }
    if (onMoon)
    {
        // Silver with a little blue, and smooth enough to shine.
        color = dot(color, vec3(0.35, 0.60, 0.05)) * vec3(0.58, 0.68, 0.85);
        float halfway = (abs(facingSun) + abs(facingEye)) / sqrt(max(2.0 - 2.0 * sunBehind, 0.05));
        shine = 0.06 * pow(clamp(halfway, 0.0, 1.0), 14.0);
    }

    // Leaves are thin: light from behind shines through in a warmer green.
    vec3 light = lightSurface(color, abs(facingSun), facingUp, lit * (facingSun > 0.0 ? 1.0 : 0.45), open, shine);
    light += onMountain ? 0.26 * color * (0.5 + 0.5 * open) : vec3(0.0);  // from the snow all around
    float through = lit * pow(max(sunBehind, 0.0), 3.0);
    return light + color * (onMoon ? vec3(1.2, 1.4, 1.7) : onMountain ? vec3(0.85, 0.80, 0.70) : vec3(2.6, 2.0, 0.7)) * (lab ? 0.15 : jungle ? 2.6 * max(breakLight, 0.0) : 1.0) * through;
}

// The sun is not a point. "spot" picks a part of it: (0, 0) is the middle, length 1 the rim.
vec3 aimAtSun(vec3 sun, vec2 spot)
{
    vec3 sideways = normalize(cross(sun, vec3(0.0, 1.0, 0.0)));
    return normalize(sun + (lab ? 0.10 : 0.022) * (spot.x * sideways + spot.y * cross(sun, sideways)));
}

// 1 if the sun can be seen from here, 0 if a tree is in the way. For flat
// positions and straight sunlight. Bending it in wind and morphing space as well would
// mean searching for the path from every point to the sun.
float sunlightAt(vec3 position, vec3 sun)
{
    for (int tree = 0; tree < treeCount; ++tree)
    {
        float nearest = 60.0;
        TreeHit hit;
        if (searchTree(tree, toTree(tree, position), turnToTree(tree, sun) / treePlace[tree].w, true,
                       nearest, hit))
        {
            return 0.0;
        }
    }
    return 1.0;
}
