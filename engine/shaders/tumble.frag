
// Tumbling space. Every point is an orientation of a rigid body, written as a
// unit quaternion, and moving through the space means turning that body. Light
// travels the way the body would spin if you threw it:
//
//     dq/dt = q * w / 2              the orientation turns with angular velocity w
//     I dw/dt = (I w) x w            Euler's equation for a free spinning body
//
// I holds the three moments of inertia. If they are all equal this is an ordinary
// round 3-sphere. If all three differ, spinning about the middle axis is unstable
// and flips over again and again (the tennis racket effect), and so does light.
//
// The flat copy is the same scene with the bending switched off: w stays constant,
// and the cubes and rods form an endless grid. Close by, the two look the same.
//
// Joined after look.glsl.

#define MAX_STEPS 500

in vec2 screen;

uniform vec4 eyePlace;      // quaternion, (x, y, z, w)
uniform mat3 eyeRotation;   // camera axes, measured along the three body axes
uniform vec2 imageSize;
uniform float tanHalfFov;
uniform float stepSize;
uniform vec3 moments;
uniform vec2 jitter;      // moves the rays by part of a pixel, for smooth edges
uniform vec3 skyColor;    // simple look only
uniform bool flatCopy;
uniform vec3 eyeOffset;   // where we are in the flat copy, from the nearest big cube

out vec4 outColor;

const float fogDistance = 7.0;
const float maxDistance = 24.0;

const float bigCube = 0.13;    // half sizes, in the cube's own coordinates
const float smallCube = 0.05;
const float rodRadius = 0.018;

vec4 multiply(vec4 a, vec4 b)
{
    return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz));
}

vec4 conjugate(vec4 q)
{
    return vec4(-q.xyz, q.w);
}

// How the angular velocity changes (Euler's equation).
vec3 spinChange(vec3 w)
{
    return cross(moments * w, w) / moments;
}

// One fourth-order step. The angular velocity does not depend on the orientation, so it
// goes first. The orientation then follows in a single turn: the average angular velocity,
// corrected for the axis moving meanwhile (a Magnus expansion).
void advance(inout vec4 q, inout vec3 w, float h)
{
    vec3 dw1 = spinChange(w);
    vec3 dw2 = spinChange(w + 0.5 * h * dw1);
    vec3 dw3 = spinChange(w + 0.5 * h * dw2);
    vec3 dw4 = spinChange(w + h * dw3);
    vec3 end = w + h / 6.0 * (dw1 + 2.0 * dw2 + 2.0 * dw3 + dw4);
    vec3 middle = 0.5 * (w + end) + 0.125 * h * (dw1 - dw4);
    vec3 turn = h / 12.0 * (w + 4.0 * middle + end) + h * h / 24.0 * cross(w, end);
    float square = dot(turn, turn);

    // Sine and cosine of half the angle, as series: the steps are short.
    float s = 1.0 - square * (1.0 / 6.0 - square * (1.0 / 120.0 - square / 5040.0));
    float c = 1.0 - square * (0.5 - square * (1.0 / 24.0 - square / 720.0));
    q = vec4(q.w * s * turn + c * q.xyz + s * cross(q.xyz, turn), c * q.w - s * dot(q.xyz, turn));
    w = end;
}

// Face colours in the order +X -X +Y -Y +Z -Z, as on the cube in the other spaces.
const vec3 faceColors[6] = vec3[6](
    vec3(0.90, 0.30, 0.25), vec3(0.95, 0.60, 0.20), vec3(0.95, 0.90, 0.80),
    vec3(0.60, 0.35, 0.75), vec3(0.25, 0.55, 0.90), vec3(0.30, 0.75, 0.45));

// What a ray ran into. "gradient" says which way is out of the surface.
struct Surface
{
    vec3 color;
    vec4 point;
    vec4 gradient;
};

// A cube. "a" and "b" are the ends of the ray segment seen from the cube's centre.
// A point (v, w) is inside when every |v| is at most size * w.
void hitCube(vec4 a, vec4 b, float size, bool colorful, vec3 plainColor,
             inout float nearest, inout Surface surface)
{
    // Clip the segment against the six faces.
    float first = 0.0;
    float last = 1.0;
    int face = -1;
    for (int i = 0; i < 6; ++i)
    {
        int axis = i / 2;
        float side = (i % 2 == 0) ? 1.0 : -1.0;
        float insideA = size * a.w - side * a[axis];
        float insideB = size * b.w - side * b[axis];
        if (insideA < 0.0 && insideB < 0.0)
        {
            return;
        }
        if (insideA < 0.0)
        {
            float crossing = insideA / (insideA - insideB);
            if (crossing >= first)
            {
                first = crossing;
                face = i;
            }
        }
        else if (insideB < 0.0)
        {
            last = min(last, insideA / (insideA - insideB));
        }
    }
    if (face < 0 || first > last || first > nearest)
    {
        return;
    }
    nearest = first;

    vec3 base = colorful ? faceColors[face] : plainColor * (0.65 + 0.07 * float(face));

    // Darken the borders of each face so the shape stays readable.
    vec4 point = mix(a, b, first);
    vec3 onFace = abs(point.xyz / (point.w * size));
    onFace[face / 2] = 0.0;
    float edge = max(onFace.x, max(onFace.y, onFace.z));

    surface.color = base * (edge > 0.9 ? 0.55 : 1.0);
    surface.point = point;
    surface.gradient = vec4(0.0, 0.0, 0.0, -size);
    surface.gradient[face / 2] = (face % 2 == 0) ? 1.0 : -1.0;
}

// A rod: the places where the two coordinates "off" are both nearly zero.
void hitRod(vec4 a, vec4 b, ivec2 off, ivec2 along, float radius, vec3 rodColor,
            inout float nearest, inout Surface surface)
{
    vec2 start = vec2(a[off.x], a[off.y]);
    vec2 move = vec2(b[off.x], b[off.y]) - start;
    float square = dot(move, move);
    float middle = dot(start, move);
    float outside = dot(start, start) - radius * radius;
    float discriminant = middle * middle - square * outside;
    if (outside < 0.0 || square == 0.0 || discriminant < 0.0)
    {
        return;
    }
    float root = sqrt(discriminant);
    float first = (-middle - root) / square;
    if (first < 0.0 || first > nearest)
    {
        return;
    }
    nearest = first;

    vec4 point = mix(a, b, first);
    float turn = flatCopy ? 0.5 * point[along.x] : atan(point[along.y], point[along.x]);
    float stripe = fract(turn * 16.0 / 6.2831853) < 0.5 ? 1.0 : 0.7;

    // The simple look has no lighting, so it fakes roundness here.
    float round = simpleLook ? 0.5 + 0.5 * root / (sqrt(square) * radius) : 1.0;
    surface.color = rodColor * stripe * round;
    surface.point = point;
    surface.gradient = vec4(0.0);
    surface.gradient[off.x] = point[off.x];
    surface.gradient[off.y] = point[off.y];
}

const vec3 red = vec3(0.95, 0.35, 0.35);
const vec3 green = vec3(0.40, 0.85, 0.45);
const vec3 blue = vec3(0.40, 0.60, 1.00);

// The scene: 8 big cubes at the points 1, i, j, k and their opposites, joined by
// rods along the three body axes, with 16 small cubes in the gaps between them.
bool findHit(vec4 from, vec4 to, out float nearest, inout Surface surface)
{
    nearest = 1.0;
    surface.color = vec3(-1.0);
    vec4 middle = 0.5 * (from + to);
    vec4 size = abs(middle);

    // The closest big cube is the one along the largest coordinate.
    float largest = max(max(size.x, size.y), max(size.z, size.w));
    if (largest > 0.88)
    {
        vec4 center = vec4(equal(size, vec4(largest))) * sign(middle);
        hitCube(multiply(conjugate(center), from), multiply(conjugate(center), to), bigCube, true,
                vec3(0.0), nearest, surface);
    }

    // The small cubes sit at (+-1/2, +-1/2, +-1/2, +-1/2).
    if (dot(size, vec4(0.5)) > 0.96)
    {
        vec4 center = mix(vec4(-0.5), vec4(0.5), greaterThan(middle, vec4(0.0)));
        vec3 plainColor = 0.55 + 0.45 * center.xyz * sign(center.w);
        hitCube(multiply(conjugate(center), from), multiply(conjugate(center), to), smallCube,
                false, plainColor, nearest, surface);
    }

    // Almost every segment misses all six rods. Rule that out for all of them at once.
    vec4 move = to - from;
    vec4 moveMove = move * move;
    vec4 fromMove = from * move;
    vec4 fromFrom = from * from;
    vec3 squareA = moveMove.yxx + moveMove.zzy;
    vec3 squareB = moveMove.xyz + moveMove.w;
    vec3 middleA = fromMove.yxx + fromMove.zzy;
    vec3 middleB = fromMove.xyz + fromMove.w;
    vec3 outsideA = fromFrom.yxx + fromFrom.zzy - rodRadius * rodRadius;
    vec3 outsideB = fromFrom.xyz + fromFrom.w - rodRadius * rodRadius;
    bvec3 closeA = greaterThanEqual(middleA * middleA, squareA * outsideA);
    bvec3 closeB = greaterThanEqual(middleB * middleB, squareB * outsideB);
    // Each rod can only be hit while we come closer to it, and before we are past it.
    vec3 aheadA = vec3(lessThan(middleA, vec3(0.0))) * vec3(greaterThan(squareA + middleA, -sqrt(squareA) * rodRadius));
    vec3 aheadB = vec3(lessThan(middleB, vec3(0.0))) * vec3(greaterThan(squareB + middleB, -sqrt(squareB) * rodRadius));
    if (dot(vec3(closeA), aheadA) + dot(vec3(closeB), aheadB) == 0.0)
    {
        return surface.color.r >= 0.0;
    }

    hitRod(from, to, ivec2(1, 2), ivec2(3, 0), rodRadius, red, nearest, surface);
    hitRod(from, to, ivec2(0, 3), ivec2(1, 2), rodRadius, red, nearest, surface);
    hitRod(from, to, ivec2(0, 2), ivec2(3, 1), rodRadius, green, nearest, surface);
    hitRod(from, to, ivec2(1, 3), ivec2(2, 0), rodRadius, green, nearest, surface);
    hitRod(from, to, ivec2(0, 1), ivec2(3, 2), rodRadius, blue, nearest, surface);
    hitRod(from, to, ivec2(2, 3), ivec2(0, 1), rodRadius, blue, nearest, surface);
    return surface.color.r >= 0.0;
}

// The same for the flat copy, where big cubes repeat every "spacing" along each
// axis. That is how far apart joined cubes are in the curved space too.
bool findHitFlat(vec3 from, vec3 to, out float nearest, inout Surface surface)
{
    const float spacing = 3.14159265;
    nearest = 1.0;
    surface.color = vec3(-1.0);
    vec3 middle = 0.5 * (from + to);

    vec3 center = spacing * round(middle / spacing);
    vec4 a = vec4(from - center, 1.0);
    vec4 b = vec4(to - center, 1.0);
    hitCube(a, b, 2.0 * atan(bigCube), true, vec3(0.0), nearest, surface);
    hitRod(a, b, ivec2(1, 2), ivec2(0, 0), 2.0 * rodRadius, red, nearest, surface);
    hitRod(a, b, ivec2(0, 2), ivec2(1, 1), 2.0 * rodRadius, green, nearest, surface);
    hitRod(a, b, ivec2(0, 1), ivec2(2, 2), 2.0 * rodRadius, blue, nearest, surface);

    center = spacing * (floor(middle / spacing) + 0.5);
    hitCube(vec4(from - center, 1.0), vec4(to - center, 1.0), 2.0 * atan(smallCube), false,
            vec3(0.775), nearest, surface);
    return surface.color.r >= 0.0;
}

// Lit by a lamp we carry. Its light bends exactly like our view, so it always
// arrives from the direction we are looking from, and nothing we see is in shadow.
vec3 finalColor(Surface surface, vec3 w, float travelled)
{
    float fog = exp(-travelled / fogDistance);
    if (simpleLook)
    {
        return mix(skyColor, surface.color, fog);
    }

    // Find how fast we leave the surface when moving along each body axis.
    vec4 p = surface.point;
    vec4 g = surface.gradient;
    vec3 slope = flatCopy ? g.xyz : p.w * g.xyz + cross(g.xyz, p.xyz) - g.w * p.xyz;
    vec3 normal = normalize(slope / sqrt(moments));
    vec3 direction = normalize(w * sqrt(moments));
    float facing = abs(dot(normal, direction));

    vec3 color = toLinear(surface.color);
    vec3 lamp = vec3(1.9, 1.7, 1.45) * facing;
    vec3 rim = vec3(0.10, 0.16, 0.38) * pow(1.0 - facing, 2.0);
    color = color * (lamp + vec3(0.07, 0.08, 0.13)) + rim + 0.35 * pow(facing, 50.0);
    return mix(vec3(0.010, 0.014, 0.040), color, fog);
}

vec3 emptyColor()
{
    return simpleLook ? skyColor : vec3(0.010, 0.014, 0.040);
}

vec3 traceFlat(vec3 x, vec3 w)
{
    float h = 0.6 / length(w);
    for (float travelled = 0.0; travelled < maxDistance; travelled += h)
    {
        float nearest;
        Surface surface;
        if (findHitFlat(x, x + w * h, nearest, surface))
        {
            return finalColor(surface, w, travelled + nearest * h);
        }
        x += w * h;
    }
    return emptyColor();
}

vec3 trace(vec4 q, vec3 w)
{
    float travelled = 0.0;
    float nearest;
    Surface surface;
    int i = 0;
    while (i < MAX_STEPS && travelled < maxDistance)
    {
        // The graphics card works on groups of pixels, which wait for each other. So
        // let the whole group arrive somewhere before anyone looks closely.
        float h = 0.0;
        vec4 from = q;
        vec3 fromW = w;
        bool close = false;
        for (; i < MAX_STEPS && travelled < maxDistance && !close; ++i)
        {
            // Turn by about the same angle in every step.
            travelled += h;
            h = 0.8 * stepSize / length(w) * 1.35;
            from = q;
            fromW = w;
            advance(q, w, h);
            close = findHit(from, q, nearest, surface);
        }
        if (!close)
        {
            break;
        }

        // The ray really curves between the two points, so go back and take
        // this last stretch in smaller steps to land in the exact spot.
        const int pieces = 6;
        float piece = h / float(pieces);
        vec4 a = from;
        for (int k = 0; k < pieces; ++k)
        {
            vec4 b = a;
            advance(b, fromW, piece);
            if (findHit(a, b, nearest, surface))
            {
                // Fog gives a sense of depth; light can circle this space for ever.
                float distance = travelled + (float(k) + nearest) * piece;
                return finalColor(surface, fromW, distance);
            }
            a = b;
        }
        // It was a near miss after all; carry on.
        travelled += h;
    }
    return emptyColor();
}

void main()
{
    vec2 position = ((screen + jitter / imageSize) * 2.0 - 1.0) * tanHalfFov;
    position.x *= imageSize.x / imageSize.y;
    vec3 direction = normalize(eyeRotation * vec3(position, -1.0));

    // Turning about an axis with a large moment covers more distance, so the
    // angular velocity that moves at speed 1 is smaller there.
    vec3 w = direction / sqrt(moments);
    vec3 color = flatCopy ? traceFlat(eyeOffset, w) : trace(eyePlace, w);
    if (ugly)
    {
        // Nearly black and white, with only the reds left.
        float light = dot(color, vec3(0.30, 0.55, 0.15));
        float red = clamp((color.r - max(color.g, color.b)) / max(color.r, 1e-4), 0.0, 1.0);
        color = 0.17 * light * mix(vec3(0.95, 1.0, 1.06), vec3(1.7, 0.45, 0.35), 0.75 * red);
    }
    outColor = vec4(simpleLook ? color : toScreen(color), 1.0);
}
