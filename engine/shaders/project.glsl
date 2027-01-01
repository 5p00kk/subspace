// One way into every space. Whatever is built, painted and lit in ordinary flat coordinates,
// in units, gets to its place in flat or hyperbolic space with these. Points and directions there
// have four numbers, see geometry.hpp.

uniform bool hyperbolic;
uniform float unitsPerRadius;  // 1 in flat space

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

// Goes along the floor first, and then straight up, like placeOnFloor() in geometry.cpp. So
// distances from the middle and heights stay what they are. Far from the middle there is more
// room all around than in flat space, and things get wider there.
vec4 intoCurved(vec3 place, float radius)
{
    place /= radius;
    float r = max(length(place.xz), 1e-6);
    vec2 along = place.xz * sinh(r) / r;
    return vec4(cosh(place.y) * along.x, sinh(place.y), cosh(place.y) * along.y, cosh(place.y) * cosh(r));
}

vec4 intoSpace(vec3 place)
{
    return hyperbolic ? intoCurved(place, unitsPerRadius) : vec4(place, 1.0);
}

// On the way from flat to hyperbolic space everything is still built and lit in flat space, but it
// is seen where it belongs in a space that curves more and more. Only used in vertex shaders.
uniform float bentRadius;  // the curvature radius by now, in units, or 0 without any of this
uniform mat4 bentView;     // world -> camera in that space

// What the projection of flat space needs to show a point of the curved one.
vec4 flatten(vec4 inCamera)
{
    return vec4(bentRadius * inCamera.xyz, inCamera.w);
}

// The same for something at a place in flat coordinates.
vec4 bend(vec3 place)
{
    return flatten(bentView * intoCurved(place, bentRadius));
}

// The camera's frame as far as light and mist care: where it is seen, but as far away as in flat space.
vec4 bentPlace(vec4 seen, vec4 inCamera)
{
    return vec4(normalize(seen.xyz) * length(inCamera.xyz), 1.0);
}

// Straight up from a point on the floor, by a height in units.
vec4 raise(vec4 onFloor, float height)
{
    height /= unitsPerRadius;
    return hyperbolic ? cosh(height) * onFloor + sinh(height) * vec4(0.0, 1.0, 0.0, 0.0) : onFloor + vec4(0.0, height, 0.0, 0.0);
}

// Things that a matrix puts into their place, such as trees and rocks. Straight edges of their
// triangles stay straight. "place" is a corner around their own middle, in units, and "facing" a
// direction there.
vec4 cornerInSpace(vec3 place)
{
    return vec4(place / unitsPerRadius, 1.0);
}

vec4 facingInSpace(vec3 place, vec3 facing)
{
    return vec4(facing, hyperbolic ? dot(facing, place) / unitsPerRadius : 0.0);
}

// The reverse of intoSpace().
vec3 intoFlat(vec4 point)
{
    if (!hyperbolic)
    {
        return point.xyz;
    }
    float height = asinh(point.y);
    float r = max(length(point.xz), 1e-6);
    vec2 along = point.xz * asinh(r / cosh(height)) / r;
    return unitsPerRadius * vec3(along.x, height, along.y);
}

// The directions away from the middle, up, and around it, at a point.
mat3x4 framesAt(vec4 point)
{
    float r = max(length(point.xz), 1e-6);
    vec2 out2 = point.xz / r;
    float high = sqrt(1.0 + point.y * point.y);
    float far = r / high;                 // sinh of the way along the floor
    float farther = sqrt(1.0 + far * far);  // and cosh
    return mat3x4(vec4(farther * out2.x, 0.0, farther * out2.y, far),
                  vec4(point.y * far * out2.x, high, point.y * far * out2.y, point.y * farther),
                  vec4(-out2.y, 0.0, out2.x, 0.0));
}

// A direction at a point, as it is in flat coordinates there, and the reverse.
vec3 turnIntoFlat(vec4 point, vec4 direction)
{
    if (!hyperbolic)
    {
        return direction.xyz;
    }
    mat3x4 frame = framesAt(point);
    vec2 out2 = point.xz / max(length(point.xz), 1e-6);
    float away = product(direction, frame[0]);
    float around = product(direction, frame[2]);
    return vec3(away * out2.x - around * out2.y, product(direction, frame[1]), away * out2.y + around * out2.x);
}

vec4 turnIntoSpace(vec4 point, vec3 direction)
{
    if (!hyperbolic)
    {
        return vec4(direction, 0.0);
    }
    vec2 out2 = point.xz / max(length(point.xz), 1e-6);
    return framesAt(point) * vec3(dot(direction.xz, out2), direction.y, dot(direction.xz, vec2(-out2.y, out2.x)));
}

// Where we get by going this far, in units, in a straight line.
vec4 goStraight(vec4 from, vec4 direction, float distance)
{
    float way = distance / unitsPerRadius;
    return hyperbolic ? cosh(way) * from + sinh(way) * direction : from + way * direction;
}

// In curvature radii.
float distanceBetween(vec4 a, vec4 b)
{
    vec4 way = a - b;  // more exact than acosh() for what is close
    return hyperbolic ? 2.0 * asinh(0.5 * sqrt(max(product(way, way), 0.0))) : length(way.xyz);
}

// How far a straight line has to go up to this height, in units, or -1 if it never gets there.
float wayToHeight(vec4 from, vec4 direction, float height)
{
    if (!hyperbolic)
    {
        return direction.y > 1e-4 ? (height - from.y) / direction.y : -1.0;
    }
    float goal = sinh(height / unitsPerRadius);
    float rising = from.y + direction.y;
    float inside = goal * goal - from.y * from.y + direction.y * direction.y;
    return rising > 1e-4 && inside > 0.0 ? unitsPerRadius * log((goal + sqrt(inside)) / rising) : -1.0;
}

// The flat coordinates of something beside the camera, whose own ones are in units too.
vec3 placeFromCamera(mat4 worldFromCamera, vec3 inCamera)
{
    vec3 near = inCamera / unitsPerRadius;
    return intoFlat(worldFromCamera * vec4(near, hyperbolic ? sqrt(1.0 + dot(near, near)) : 1.0));
}
