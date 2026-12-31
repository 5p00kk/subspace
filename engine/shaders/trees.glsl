
// Trees made of real triangles, and rays that find them. Joined after look and
// sand.glsl, whose grain bumps serve as bark.
// See tree_model.hpp for the layout of the data.

#define MAX_TREES 16   // must match nature.cpp

uniform samplerBuffer treeTriangles;  // 6 entries per triangle: (position, v), (normal, u)
uniform samplerBuffer treeNodes;      // 2 entries per node: (low, first), (high, count)

uniform int treeCount;
uniform vec4 treePlace[MAX_TREES];      // foot of the trunk, and size
uniform vec4 treeCrown[MAX_TREES];      // centre and radius, in the tree's own frame
uniform vec3 treeLeafColor[MAX_TREES];
uniform vec2 treeTurn[MAX_TREES];       // cosine and sine of the angle it is turned by
uniform vec3 treeLow[MAX_TREES];        // box around it, in its own frame
uniform vec3 treeHigh[MAX_TREES];
uniform int treeRoot[MAX_TREES];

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
    vec3 inverseMove = invert(move);
    int waiting[32];
    int count = 0;
    int node = treeRoot[tree];
    bool found = false;

    if (enterBox(treeLow[tree], treeHigh[tree], from, inverseMove, nearest) > 1e29)
    {
        return false;
    }

    int first = int(texelFetch(treeNodes, 2 * node).w);
    int triangles = int(texelFetch(treeNodes, 2 * node + 1).w);
    for (int guard = 0; guard < 600; ++guard)
    {
        if (triangles == 0)
        {
            // Look into the closer of the two boxes first and remember the other.
            vec4 lowA = texelFetch(treeNodes, 2 * first);
            vec4 highA = texelFetch(treeNodes, 2 * first + 1);
            vec4 lowB = texelFetch(treeNodes, 2 * first + 2);
            vec4 highB = texelFetch(treeNodes, 2 * first + 3);
            float a = enterBox(lowA.xyz, highA.xyz, from, inverseMove, nearest);
            float b = enterBox(lowB.xyz, highB.xyz, from, inverseMove, nearest);
            if (min(a, b) < 1e29)
            {
                if (max(a, b) < 1e29 && count < 32)
                {
                    waiting[count++] = a <= b ? first + 1 : first;
                }
                first = int(a <= b ? lowA.w : lowB.w);
                triangles = int(a <= b ? highA.w : highB.w);
                continue;
            }
        }
        for (int i = first; i < first + triangles; ++i)
        {
            // Moeller-Trumbore: solve for the hit point in terms of the corners.
            vec3 corner = texelFetch(treeTriangles, 6 * i).xyz;
            vec3 edge1 = texelFetch(treeTriangles, 6 * i + 2).xyz - corner;
            vec3 edge2 = texelFetch(treeTriangles, 6 * i + 4).xyz - corner;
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
        first = int(texelFetch(treeNodes, 2 * node).w);
        triangles = int(texelFetch(treeNodes, 2 * node + 1).w);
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

// The same for either look. "facingEye" is a cosine as well.
vec3 treeColor(int tree, vec3 local, vec2 uv, float facingSun, float facingUp, float facingEye,
               float sunBehind, float lit)
{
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
        return lightSurface(color, facingSun, facingUp, lit, open, 0.0);
    }

    float number = round(uv.y / 4.0);
    float across = uv.y - 4.0 * number;
    float shade = fract(number * 0.618);
    vec3 color = treeLeafColor[tree] * (0.65 + 0.7 * shade);
    color = mix(color, color.grr * vec3(1.0, 0.9, 0.2), 0.25 * fract(number * 0.377));

    // A pale rib down the middle.
    color *= 1.0 + 0.5 * (1.0 - smoothstep(0.04, 0.14, abs(across)));

    // Leaves are thin: light from behind shines through in a warmer green.
    vec3 light = lightSurface(color, abs(facingSun), facingUp, lit * (facingSun > 0.0 ? 1.0 : 0.45), open, 0.0);
    float through = lit * pow(max(sunBehind, 0.0), 3.0);
    return light + color * vec3(2.6, 2.0, 0.7) * through;
}

// The sun is not a point. "spot" picks a part of it: (0, 0) is the middle, length 1 the rim.
vec3 aimAtSun(vec3 sun, vec2 spot)
{
    vec3 sideways = normalize(cross(sun, vec3(0.0, 1.0, 0.0)));
    return normalize(sun + 0.022 * (spot.x * sideways + spot.y * cross(sun, sideways)));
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
