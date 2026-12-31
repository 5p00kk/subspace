
// Follows one bent light ray per pixel through a world with a floor and, in the
// simple look, boxes. In the pretty look trees stand in their place.
// This file is joined after look, sand and trees.glsl and before one more file that says how light
// moves in that space, by defining the functions declared below.
//
// A ray is a position x and a direction q (what the eye sees along).

#define MAX_BOXES 16   // must match ray_renderer.cpp
#define MAX_STEPS 400

in vec2 screen;

uniform vec3 eyePosition;
uniform mat3 eyeRotation;
uniform vec2 imageSize;
uniform float tanHalfFov;
uniform float stepSize;

uniform vec2 jitter;       // moves the rays by part of a pixel, for smooth edges
uniform vec3 skyColor;     // simple look only
uniform vec3 sunDirection;
uniform int boxCount;
uniform vec3 boxCenter[MAX_BOXES];
uniform vec3 boxHalfSize[MAX_BOXES];
uniform float boxTop;  // height of the tallest box
uniform vec3 boxFaceColor[MAX_BOXES * 6];

out vec4 outColor;

// How x and q change as we follow the ray away from the eye. |q| is close to 1.
void rayChange(vec3 x, vec3 q, out vec3 dx, out vec3 dq);
// How far to go before looking again. "travelled" is the distance so far.
float chooseStep(vec3 x, float travelled);
// Extra floor markings, drawn under and over the grid lines.
vec3 paintUnderGrid(vec3 color, vec2 position);
vec3 paintOverGrid(vec3 color, vec2 position, vec2 pixel);
// Which part of the sky a ray shows, from its directions at the eye and at its end.
vec3 skyDirection(vec3 atEye, vec3 atEnd);
// Whether the ground runs on to a level horizon, where distant dunes can stand.
bool hasHorizon();
// Light given off by the floor itself in the pretty look.
vec3 floorGlow(vec2 position, vec2 pixel);

const float worldEdge = 60.0;       // beyond this, a ray has reached the sky
const float floorEdge = 45.0;       // the floor has faded out completely here
const float maxLogRedshift = 10.0;  // give up on light stretched e^10 times

const int DARK = 0;  // no light can come from here
const int SKY = 1;
const int FLOOR = 2;
const int BOX = 3;
const int TREE = 4;

struct Hit
{
    int kind;
    vec3 position;
    vec3 direction;  // of the ray, where it ended
    vec3 color;      // boxes only
    TreeHit onTree;  // trees only
    float travelled;  // how far the light came
};

// One fourth-order Runge-Kutta step.
void advance(inout vec3 x, inout vec3 q, float h)
{
    vec3 dx1, dx2, dx3, dx4, dq1, dq2, dq3, dq4;
    rayChange(x, q, dx1, dq1);
    rayChange(x + 0.5 * h * dx1, q + 0.5 * h * dq1, dx2, dq2);
    rayChange(x + 0.5 * h * dx2, q + 0.5 * h * dq2, dx3, dq3);
    rayChange(x + h * dx3, q + h * dq3, dx4, dq4);
    x += h / 6.0 * (dx1 + 2.0 * dx2 + 2.0 * dx3 + dx4);
    q += h / 6.0 * (dq1 + 2.0 * dq2 + 2.0 * dq3 + dq4);
}

// Finds where the segment from "from" to "from + move" enters a box, as a
// fraction of the segment. Leaves "nearest" alone if it misses or is farther.
void hitBox(int index, vec3 from, vec3 move, inout float nearest, inout vec3 color)
{
    // Nudge zero components so the division below is safe.
    vec3 safeMove = mix(move, vec3(1e-7), lessThan(abs(move), vec3(1e-7)));
    vec3 middle = (boxCenter[index] - from) / safeMove;
    vec3 reach = boxHalfSize[index] / abs(safeMove);
    vec3 enter = middle - reach;
    vec3 leave = middle + reach;
    float first = max(enter.x, max(enter.y, enter.z));
    float last = min(leave.x, min(leave.y, leave.z));

    if (first > last || first < 0.0 || first > nearest)
    {
        return;
    }
    nearest = first;

    // The face we came through is on the axis entered last. Order: +X -X +Y -Y +Z -Z.
    int axis = (first == enter.x) ? 0 : (first == enter.y) ? 1 : 2;
    int face = 2 * axis + (safeMove[axis] > 0.0 ? 1 : 0);
    color = boxFaceColor[index * 6 + face];
}

float heightAbove(vec3 position)
{
    return simpleLook ? position.y : position.y - groundAt(position.xz).x;
}

// Looks for the first thing on the straight segment between two points.
// "near" says which trees to look at, see nearTrees().
bool findHit(vec3 from, vec3 to, int near, inout Hit hit)
{
    vec3 move = to - from;
    float nearest = 1.0;
    bool found = false;

    const TreeHit noTree = TreeHit(-1, 0, vec2(0.0));
    if (!simpleLook)
    {
        TreeHit onTree = noTree;
        for (int tree = 0; tree < treeCount; ++tree)
        {
            if ((near & (1 << tree)) != 0)
            {
                found = searchTree(tree, toTree(tree, from), turnToTree(tree, move) / treePlace[tree].w,
                                   false, nearest, onTree) || found;
            }
        }
        if (found)
        {
            hit = Hit(TREE, from + nearest * move, normalize(move), vec3(0.0), onTree, 0.0);
        }
    }
    else if (min(from.y, to.y) < boxTop)
    {
        // Compare bounding spheres first; almost every box is ruled out by that.
        vec3 middle = from + 0.5 * move;
        float reach = 0.5 * length(move);
        vec3 color = vec3(-1.0);
        for (int box = 0; box < boxCount; ++box)
        {
            vec3 apart = boxCenter[box] - middle;
            float limit = reach + length(boxHalfSize[box]);
            if (dot(apart, apart) < limit * limit)
            {
                hitBox(box, from, move, nearest, color);
            }
        }
        if (color.r >= 0.0)
        {
            found = true;
            hit = Hit(BOX, from + nearest * move, normalize(move), color, noTree, 0.0);
        }
    }

    float above = heightAbove(from);
    float aboveEnd = heightAbove(to);
    if (above * aboveEnd <= 0.0 && above != aboveEnd)
    {
        // The ground is not straight, so guess where the ray meets it and correct.
        float low = 0.0;
        float high = 1.0;
        float fraction = above / (above - aboveEnd);
        for (int i = 0; i < 4 && !simpleLook; ++i)
        {
            float here = heightAbove(from + fraction * move);
            if (here * above > 0.0)
            {
                low = fraction;
                above = here;
            }
            else
            {
                high = fraction;
                aboveEnd = here;
            }
            fraction = mix(low, high, above / (above - aboveEnd + (above >= aboveEnd ? 1e-7 : -1e-7)));
        }
        if (fraction <= nearest)
        {
            found = true;
            hit = Hit(FLOOR, from + fraction * move, normalize(move), vec3(0.0), noTree, 0.0);
        }
    }
    return found;
}

// A stretch of a ray, bent smoothly between two points: a cubic curve that leaves "from"
// and reaches "to" with the right velocities. Much cheaper than following the light again.
struct Bend
{
    vec3 from;
    vec3 to;
    vec3 leaving;   // velocity at the start, times the length of the stretch
    vec3 arriving;  // and at the end
};

vec3 alongBend(Bend bend, float t)
{
    float s = 1.0 - t;
    return s * s * ((1.0 + 2.0 * t) * bend.from + t * bend.leaving) +
           t * t * ((3.0 - 2.0 * t) * bend.to - s * bend.arriving);
}

// The first place where the ray goes through the dunes, as a fraction of the stretch.
// Returns 2 if there is none.
float hitGround(Bend bend, float size)
{
    int pieces = clamp(int(ceil(size / 0.6)), 1, 8);
    float before = 0.0;
    float above = heightAbove(bend.from);
    for (int piece = 1; piece <= pieces; ++piece)
    {
        float t = float(piece) / float(pieces);
        float aboveEnd = heightAbove(alongBend(bend, t));
        if (above * aboveEnd <= 0.0 && above != aboveEnd)
        {
            // Guess where the ray meets the ground, and correct.
            float low = before;
            float high = t;
            float middle = mix(low, high, above / (above - aboveEnd));
            for (int i = 0; i < 4; ++i)
            {
                float here = heightAbove(alongBend(bend, middle));
                if (here * above > 0.0)
                {
                    low = middle;
                    above = here;
                }
                else
                {
                    high = middle;
                    aboveEnd = here;
                }
                middle = mix(low, high, above / (above - aboveEnd + (above >= aboveEnd ? 1e-7 : -1e-7)));
            }
            return middle;
        }
        before = t;
        above = aboveEnd;
    }
    return 2.0;
}

// Trees and dunes on one stretch of a ray.
bool hitDesert(Bend bend, float size, int near, bool nearGround, inout Hit hit)
{
    float ground = nearGround ? hitGround(bend, size) : 2.0;
    if (near != 0)
    {
        // Straight pieces, as many as it takes to stay within a few millimetres.
        float bulge = 0.125 * length(bend.arriving - bend.leaving);
        int pieces = clamp(int(ceil(sqrt(bulge / 0.003))), 1, 6);
        vec3 a = bend.from;
        for (int piece = 0; piece < pieces && float(piece) < ground * float(pieces); ++piece)
        {
            vec3 b = alongBend(bend, float(piece + 1) / float(pieces));
            vec3 move = b - a;
            float nearest = min(1.0, ground * float(pieces) - float(piece));
            bool found = false;
            TreeHit onTree = TreeHit(-1, 0, vec2(0.0));
            // Take the lowest bit that is set, use it, and clear it.
            for (int left = near; left != 0; left &= left - 1)
            {
                int tree = int(log2(float(left & -left)) + 0.5);
                found = searchTree(tree, toTree(tree, a), turnToTree(tree, move) / treePlace[tree].w,
                                   false, nearest, onTree) || found;
            }
            if (found)
            {
                hit = Hit(TREE, a + nearest * move, normalize(move), vec3(0.0), onTree,
                          (float(piece) + nearest) / float(pieces));
                return true;
            }
            a = b;
        }
    }
    if (ground <= 1.0)
    {
        vec3 place = alongBend(bend, ground);
        vec3 move = alongBend(bend, ground + 0.02) - alongBend(bend, ground - 0.02);
        hit = Hit(FLOOR, place, normalize(move), vec3(0.0), TreeHit(-1, 0, vec2(0.0)), ground);
        return true;
    }
    return false;
}

Hit trace(vec3 x, vec3 q)
{
    Hit hit = Hit(DARK, vec3(0.0), vec3(0.0), vec3(0.0), TreeHit(-1, 0, vec2(0.0)), 0.0);
    float travelled = 0.0;
    float logRedshift = 0.0;
    float treeTop = 0.0;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        treeTop = max(treeTop, treePlace[tree].y + treePlace[tree].w * treeHigh[tree].y + 0.2);
    }

    for (int i = 0; i < MAX_STEPS; ++i)
    {
        float h = chooseStep(x, travelled);
        vec3 from = x;
        vec3 fromQ = q;
        advance(x, q, h);

        bool close;
        if (simpleLook)
        {
            close = from.y * x.y <= 0.0 || findHit(from, x, 0, hit);
            if (close)
            {
                // The ray really curves between the two points, so go back and take
                // this last stretch in smaller steps to land in the exact spot.
                const int pieces = 6;
                vec3 a = from;
                for (int piece = 0; piece < pieces; ++piece)
                {
                    vec3 b = a;
                    advance(b, fromQ, h / float(pieces));
                    if (findHit(a, b, 0, hit))
                    {
                        return hit;
                    }
                    a = b;
                }
                // It was a near miss after all; carry on.
                hit.kind = DARK;
            }
        }
        else
        {
            float low = min(from.y, x.y);
            int near = low < treeTop ? nearTrees(from, x) : 0;
            bool nearGround = low < highestGround && max(from.y, x.y) > -highestGround;
            if (near != 0 || nearGround)
            {
                Bend bend;
                vec3 unused;
                rayChange(from, fromQ, bend.leaving, unused);
                rayChange(x, q, bend.arriving, unused);
                bend = Bend(from, x, h * bend.leaving, h * bend.arriving);
                if (hitDesert(bend, h, near, nearGround, hit))
                {
                    hit.travelled = travelled + h * hit.travelled;
                    return hit;
                }
            }
        }

        travelled += h;
        if (dot(x, x) > worldEdge * worldEdge)
        {
            hit.kind = SKY;
            hit.direction = normalize(q);
            return hit;
        }

        // Only the direction of q matters, but its growth tells how far the light
        // has been stretched on its way to us.
        float size = length(q);
        q /= size;
        logRedshift += log(size);
        if (logRedshift > maxLogRedshift)
        {
            break;
        }
    }
    return hit;
}

vec3 simpleFloor(vec2 position, vec2 pixel)
{
    vec3 color = paintUnderGrid(skyColor, position);

    vec2 cells = lineCoverage(position, 1.0, pixel);
    color = mix(color, vec3(0.22, 0.27, 0.37), max(cells.x, cells.y));
    vec2 tiles = lineCoverage(position - 0.5 * tileSize, tileSize, pixel);
    color = mix(color, vec3(0.55, 0.65, 0.82), max(tiles.x, tiles.y));

    // The landmark lines through the middle: red along x, blue along z.
    if (max(abs(position.x), abs(position.y)) < 0.5 * tileSize)
    {
        vec2 axes = clamp(1.0 - abs(position) / pixel, 0.0, 1.0);
        color = mix(color, vec3(0.90, 0.35, 0.35), axes.y);
        color = mix(color, vec3(0.30, 0.50, 1.00), axes.x);
    }

    color = paintOverGrid(color, position, pixel);
    return mix(color, skyColor, smoothstep(0.5 * floorEdge, floorEdge, length(position)));
}

vec3 simpleColor(Hit hit, vec2 pixel)
{
    if (hit.kind == SKY)
    {
        return skyColor;
    }
    if (hit.kind == FLOOR)
    {
        return simpleFloor(hit.position.xz, pixel);
    }
    return (hit.kind == BOX) ? hit.color : vec3(0.0);
}

vec3 prettyColor(Hit hit, vec3 atEye, vec2 pixel, vec2 across, vec2 down)
{
    const vec3 up = vec3(0.0, 1.0, 0.0);
    if (hit.kind == DARK)
    {
        return vec3(0.0);
    }
    vec3 toSky = skyDirection(atEye, hit.direction);
    if (hit.kind == SKY)
    {
        return skyView(toSky, up, sunDirection, hasHorizon());
    }

    vec3 sun = sunDirection;

    if (hit.kind == TREE)
    {
        int tree = hit.onTree.tree;
        TreeSurface surface = treeSurfaceAt(hit.onTree);
        vec3 normal = turnFromTree(tree, surface.normal);
        vec3 color = treeColor(tree, surface.local, surface.uv, dot(normal, sun), normal.y,
                               -dot(normal, hit.direction), dot(hit.direction, sun), surface.lit);
        return addMist(color, hit.travelled, toSky, up, sun);
    }

    vec2 position = hit.position.xz;
    Sand sand = sandAt(position, across, down, groundAt(position).yz);
    vec3 color = drawGrid(sand.color, position, pixel);
    float facingSun = dot(sand.normal, sun);
    float open = 1.0;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        float distance = length(position - treePlace[tree].xz) / treePlace[tree].w;
        open *= 1.0 - 0.45 * exp(-0.8 * distance * distance) - 0.25 * exp(-12.0 * distance * distance);
    }
    float lit = sunlightOnFloor(position, across, down);
    if (ugly)
    {
        color = ashAt(position, pixel, groundAt(position), sun, lit, open);
        color = drawGrid(color, position, pixel);
        color += 0.10 * dot(floorGlow(position, pixel), vec3(0.5, 0.3, 0.2)) * vec3(1.0, 0.62, 0.55);
    }
    else if (jungle)
    {
        color = mossAt(position, pixel, groundAt(position), sun, lit, open);
        color = drawGrid(color, position, pixel);
    }
    else
    {
        color = lightSurface(color, facingSun, 1.0, lit, open, 0.0);
    }
    color += ugly ? vec3(0.0) : floorGlow(position, pixel);

    // Let the floor dissolve into the haze before it ends.
    color = addMist(color, hit.travelled, toSky, up, sun);
    vec3 sky = skyLight(toSky, up, sunDirection);
    return mix(color, sky, smoothstep(0.4 * floorEdge, floorEdge, length(position)));
}

void main()
{
    vec2 position = ((screen + jitter / imageSize) * 2.0 - 1.0) * tanHalfFov;
    position.x *= imageSize.x / imageSize.y;
    vec3 direction = normalize(eyeRotation * vec3(position, -1.0));
    Hit hit = trace(eyePosition, direction);

    // How far apart neighbouring pixels land on the floor. Comparing with the
    // neighbours works however strangely the space spreads the rays.
    vec2 across = dFdx(hit.position.xz);
    vec2 down = dFdy(hit.position.xz);
    vec2 pixel = max(sqrt(across * across + down * down), vec2(1e-5));

    outColor = vec4(simpleLook ? simpleColor(hit, pixel) : toScreen(prettyColor(hit, direction, pixel, across, down)), 1.0);
}
