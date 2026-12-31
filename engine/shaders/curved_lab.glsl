// The lab in hyperbolic space: a room with ten straight walls, and only right angles. Joined after
// lab.glsl, whose paint it uses.
//
// Points and directions are the ones from geometry.hpp. Lengths are in curvature radii, except
// those for paint, which are in units. Dividing a point by its w makes straight lines straight,
// so that is how rays are followed.

// These must match lab.cpp.
const int floorPart = 0;
const int wallPart = 1;
const int ceilingPart = 2;
const int planterPart = 3;
const int wallCount = 10;
const float toWall = 1.47460;     // from the middle; makes all corners right angles
const float halfWall = 0.80852;   // half the length of a wall

const float halfTile = 0.530638;  // of the squares that meet in fives

uniform float unitsPerRadius;
uniform vec4 eye;
uniform vec4 sun;
uniform mat4 treeFromWorld[MAX_TREES];

struct CurvedHit
{
    float distance;
    vec4 point;
    vec4 normal;
    int part;
    int number;  // of the wall, or the side of the planter
};

float product(vec4 a, vec4 b)
{
    return dot(a.xyz, b.xyz) - a.w * b.w;
}

vec4 ontoSpace(vec4 point)
{
    return point / sqrt(max(-product(point, point), 1e-9));
}

vec4 directionTo(vec4 from, vec4 to)
{
    vec4 direction = to + product(from, to) * from;
    return direction / sqrt(max(product(direction, direction), 1e-12));
}

float distanceBetween(vec4 a, vec4 b)
{
    return acosh(max(-product(a, b), 1.0));
}

// A straight plane at a right angle to a line from the middle: its normal, everywhere.
vec4 planeAt(vec3 way, float distance)
{
    return vec4(way * cosh(distance), sinh(distance));
}

vec3 wayToWall(int number)
{
    float angle = 6.2831853 * float(number) / float(wallCount);
    return vec3(sin(angle), 0.0, -cos(angle));
}

vec3 wayToSide(int number)
{
    return number == 4 ? vec3(0.0, 1.0, 0.0) : number < 2 ? vec3(number == 0 ? 1.0 : -1.0, 0.0, 0.0)
                                                          : vec3(0.0, 0.0, number == 2 ? 1.0 : -1.0);
}

vec4 planterPlane(int number)
{
    return planeAt(wayToSide(number), (number == 4 ? planterTop : planterSize + planterRim) / unitsPerRadius);
}

// The point on the floor below, and how high we are above it.
vec4 footOf(vec4 point, out float height)
{
    height = asinh(point.y);
    return vec4(point.x, 0.0, point.z, point.w) / cosh(height);
}

vec4 normalAt(vec4 point, int part, int number)
{
    if (part == wallPart)
    {
        return -planeAt(wayToWall(number), toWall);
    }
    if (part == planterPart)
    {
        return planterPlane(number);
    }
    if (part == floorPart)
    {
        return vec4(0.0, 1.0, 0.0, 0.0);
    }
    float height;
    vec4 foot = footOf(point, height);
    return -(sinh(height) * foot + vec4(0.0, cosh(height), 0.0, 0.0));
}

// How far along a line the ceiling is, which is everywhere equally high above the floor.
float toCeiling(vec3 from, vec3 way)
{
    float top = tanh(roomSize.y / unitsPerRadius);
    vec3 squash = vec3(1.0, 1.0 / top, 1.0);
    vec3 a = from * squash;
    vec3 b = way * squash;
    float square = dot(b, b);
    float half_ = dot(a, b);
    return (-half_ + sqrt(max(half_ * half_ - square * (dot(a, a) - 1.0), 0.0))) / square;
}

// A direction at a point, in the coordinates where lines are straight.
vec3 straightWay(vec4 point, vec4 direction)
{
    return normalize(direction.xyz - point.xyz / point.w * direction.w);
}

CurvedHit findCurvedRoom(vec4 from, vec4 direction)
{
    vec3 start = from.xyz / from.w;
    vec3 way = straightWay(from, direction);
    float nearest = way.y > 0.0 ? toCeiling(start, way) : -start.y / min(way.y, -1e-6);
    int part = way.y > 0.0 ? ceilingPart : floorPart;
    int number = 0;
    for (int i = 0; i < wallCount; ++i)
    {
        vec3 toward = wayToWall(i);
        float speed = dot(way, toward);
        float t = (tanh(toWall) - dot(start, toward)) / max(speed, 1e-6);
        if (speed > 0.0 && t < nearest)
        {
            nearest = t;
            part = wallPart;
            number = i;
        }
    }

    // The planter's sides are straight too.
    vec3 high = tanh(vec3(planterSize + planterRim, planterTop, planterSize + planterRim) / unitsPerRadius);
    vec3 low = vec3(-high.x, -0.1, -high.z);
    vec2 through = throughBox(low, high, start, invert(way));
    if (through.x < through.y && through.x > 0.0 && through.x < nearest)
    {
        nearest = through.x;
        part = planterPart;
        vec3 side = sideOfBox(low, high, start + nearest * way);
        number = side.y > 0.5 ? 4 : abs(side.x) > 0.5 ? (side.x > 0.0 ? 0 : 1) : (side.z > 0.0 ? 2 : 3);
    }
    vec4 point = ontoSpace(vec4(start + max(nearest, 0.0) * way, 1.0));
    return CurvedHit(distanceBetween(from, point), point, normalAt(point, part, number), part, number);
}

// Moves a point of the floor so that "distance" along x comes to the middle.
vec4 slideBack(vec4 foot, float distance)
{
    float c = cosh(distance);
    float s = sinh(distance);
    return vec4(c * foot.x - s * foot.w, foot.y, foot.z, c * foot.w - s * foot.x);
}

// Brings a point of the floor to the same place in the square tile around the middle.
vec4 intoTile(vec4 foot)
{
    for (int i = 0; i < 8; ++i)
    {
        vec2 place = foot.xz / foot.w;
        vec2 size = abs(place);
        if (max(size.x, size.y) <= tanh(halfTile))
        {
            break;
        }
        bool alongX = size.x > size.y;
        vec4 turned = alongX ? foot : foot.zyxw;
        turned = slideBack(turned, 2.0 * halfTile * sign(turned.x));
        foot = alongX ? turned : turned.zyxw;
    }
    return foot;
}

// How far the closest of the straight lines across such a tile are, in units. There are
// "count" gaps on each side, and one of them is the edge.
vec2 toLines(vec4 inTile, float count)
{
    float size = 2.0 * halfTile / count;
    vec2 line = (round(atanh(clamp(inTile.xz / inTile.w, -0.9, 0.9)) / size - 0.5) + 0.5) * size;
    return asinh(inTile.xz * cosh(line) - inTile.w * sinh(line)) * unitsPerRadius;
}

// Distance and direction from the middle of the floor, in units.
vec2 onFlatMap(vec4 foot)
{
    float r = max(length(foot.xz), 1e-6);
    return foot.xz * asinh(r) * unitsPerRadius / r;
}

// One lamp in the middle, and five around it.
const int lampCount = 6;
const float toLamp = 1.0;

void lampTurn(int number, out float c, out float s)
{
    float angle = 6.2831853 * (float(number) / 5.0) - 1.5707963;
    c = cos(angle);
    s = sin(angle);
}

vec4 lampFoot(int number)
{
    float c, s;
    lampTurn(number, c, s);
    return number == 0 ? vec4(0.0, 0.0, 0.0, 1.0) : vec4(sinh(toLamp) * vec3(c, 0.0, s), cosh(toLamp));
}

// Where a point is as seen from the middle of the closest lamp, in units on the ceiling.
vec2 fromLamp(vec4 foot, float stretch)
{
    int closest = 0;
    float most = -1e9;
    for (int i = 0; i < lampCount; ++i)
    {
        float near = product(foot, lampFoot(i));
        if (near > most)
        {
            most = near;
            closest = i;
        }
    }
    if (closest == 0)
    {
        return onFlatMap(foot) * stretch;
    }
    float c, s;
    lampTurn(closest, c, s);
    vec4 turned = vec4(c * foot.x + s * foot.z, 0.0, -s * foot.x + c * foot.z, foot.w);
    return onFlatMap(slideBack(turned, toLamp)).yx * stretch;
}

// Like labLight().
vec3 curvedLight(CurvedHit hit, float shadow)
{
    float top = (roomSize.y + 0.1) / unitsPerRadius;
    float direct = 0.0;
    for (int i = 0; i < lampCount; ++i)
    {
        vec4 foot = lampFoot(i);
        vec4 lamp = cosh(top) * foot + vec4(0.0, sinh(top), 0.0, 0.0);
        vec4 down = -(sinh(top) * foot + vec4(0.0, cosh(top), 0.0, 0.0));

        // Light spreads out faster than in flat space.
        float far = -product(hit.point, lamp);
        float square = (far * far - 1.0) * unitsPerRadius * unitsPerRadius + 0.8;
        direct += max(product(hit.normal, directionTo(hit.point, lamp)), 0.0) *
                  max(product(down, directionTo(lamp, hit.point)), 0.0) / square;
    }

    // Corners are a little darker.
    float open = 1.0;
    float height = asinh(hit.point.y) * unitsPerRadius;
    if (hit.part == wallPart || hit.part == planterPart)
    {
        open *= (1.0 - 0.30 * exp(-1.5 * max(height, 0.0))) * (1.0 - 0.30 * exp(-1.5 * max(roomSize.y - height, 0.0)));
    }
    for (int i = 0; i < wallCount; ++i)
    {
        if (hit.part != wallPart || hit.number != i)
        {
            float away = asinh(-product(hit.point, planeAt(wayToWall(i), toWall))) * unitsPerRadius;
            open *= 1.0 - 0.30 * exp(-1.5 * max(away, 0.0));
        }
    }
    return vec3(0.97, 1.0, 1.03) * (21.0 * direct * shadow + 0.50 * open);
}

// Like shadeRoom(). "direction" is the one at the hit, and "far" how long the whole way was.
vec3 shadeCurvedRoom(CurvedHit hit, vec4 direction, float far, out float gloss)
{
    float pixel = max(pixelAngle * sinh(far) * unitsPerRadius / max(abs(product(hit.normal, direction)), 0.12), 1e-4);
    float height;
    vec4 foot = footOf(hit.point, height);
    vec2 place = onFlatMap(foot);
    float stretch = cosh(height);  // how much wider everything is than on the floor below
    vec3 color = vec3(0.0);
    vec3 glow = vec3(0.0);
    gloss = 0.0;
    float shadow = 1.0;
    bool top = hit.part == planterPart && hit.number == 4;
    if (hit.part == floorPart || top)
    {
        float size = 2.0 * shadowReach;
        float level = max(log2(pixel * float(textureSize(sandShadow, 0).x) / size), 0.0);
        shadow = mix(0.35, 1.0, textureLod(sandShadow, place / size + 0.5, level).r);
    }

    if (hit.part == planterPart)
    {
        vec2 across = atanh(foot.xz / foot.w) * unitsPerRadius;
        planterAt(vec3(across.x, height * unitsPerRadius, across.y), wayToSide(hit.number), pixel, color, gloss);
    }
    else if (hit.part == floorPart)
    {
        paintFloor(place, toLines(intoTile(foot), 5.0), 0.5, pixel, color, gloss);
    }
    else if (hit.part == ceilingPart)
    {
        paintCeiling(place, toLines(intoTile(foot), 8.0) * stretch, fromLamp(foot, stretch), pixel, color, glow);
    }
    else
    {
        // The gaps between panels go straight up, so panels get wider with height.
        vec3 way = wayToWall(hit.number);
        float along = asinh(dot(foot.xz, vec2(way.z, -way.x))) * unitsPerRadius;
        vec2 onWall = vec2(along, height * unitsPerRadius);
        float width = halfWall * unitsPerRadius / 3.0;
        vec2 panel = vec2(toGrid(along, width) * stretch, toGrid(onWall.y - 0.25, 1.55));
        float number = randomIn(floor(vec2(along / width, (onWall.y - 0.25) / 1.55)) + 7.0 * float(hit.number) + 9.0);
        paintWall(onWall, panel, number, hit.number == 0, pixel, color, gloss);
    }
    return color * curvedLight(hit, shadow) + glow;
}

// Like seeReflected().
vec3 seeInCurvedMirror(vec4 from, vec4 direction, float travelled)
{
    CurvedHit hit = findCurvedRoom(from, direction);
    float nearest = hit.distance;
    TreeHit found = TreeHit(-1, 0, vec2(0.0));
    for (int tree = 0; tree < treeCount; ++tree)
    {
        // The line ends at the edge of the ball that holds the whole space.
        float size = unitsPerRadius / treePlace[tree].w;
        vec4 start = treeFromWorld[tree] * from;
        vec4 end = treeFromWorld[tree] * (from + direction);
        vec3 a = start.xyz / start.w;
        vec3 b = end.xyz / end.w;
        float part = 1.0;
        TreeHit here = TreeHit(-1, 0, vec2(0.0));
        if (searchTree(tree, turnToTree(tree, a) * size, turnToTree(tree, b - a) * size, false, part, here))
        {
            float distance = distanceBetween(start, ontoSpace(vec4(mix(a, b, part), 1.0)));
            if (distance < nearest)
            {
                nearest = distance;
                found = here;
            }
        }
    }
    if (found.tree >= 0)
    {
        // Everything in the tree's own place.
        TreeSurface surface = treeSurfaceAt(found);
        vec3 place = turnFromTree(found.tree, surface.local) * treePlace[found.tree].w / unitsPerRadius;
        vec3 facing = turnFromTree(found.tree, surface.normal);
        vec4 point = ontoSpace(vec4(place, 1.0));
        vec4 normal = vec4(facing, dot(facing, place));
        normal /= sqrt(max(product(normal, normal), 1e-12));
        vec4 toEye = directionTo(point, treeFromWorld[found.tree] * from);
        vec4 toSun = directionTo(point, treeFromWorld[found.tree] * sun);
        return treeColor(found.tree, surface.local, surface.uv, product(normal, toSun), facing.y, product(normal, toEye),
                         -product(toSun, toEye), surface.lit);
    }
    float gloss;
    return shadeCurvedRoom(hit, -directionTo(hit.point, from), travelled + hit.distance, gloss);
}
