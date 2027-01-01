// A line of sight in flat or hyperbolic space, for what is not made of triangles. On the way from
// one to the other the radius shrinks.

uniform float curveRadius;  // in units, or 0 in flat space
uniform mat4 curveTurn;     // camera -> world in the curved space
uniform vec3 eyePlace;      // in flat coordinates
uniform float lower;        // how far down the horizon is, at distance 1

struct Ray
{
    vec4 from;  // in flat space only the first three numbers count
    vec4 way;
};

Ray rayAlong(vec3 inView, vec3 direction)
{
    if (curveRadius > 0.0)
    {
        Ray ray = Ray(curveTurn[3], curveTurn * vec4(inView, 0.0));
        ray.way.y = min(ray.way.y, -ray.from.y - 0.0008);  // just below the horizon
        return ray;
    }
    return Ray(vec4(eyePlace, 1.0), vec4(direction.x, min(direction.y, -0.0012), direction.z, 0.0));
}

// The same direction as if the horizon was level.
vec3 aboveHorizon(vec3 direction)
{
    float down = lower / sqrt(1.0 + lower * lower);
    return normalize(vec3(direction.x, (direction.y + down) / (1.0 + down), direction.z));
}

// How far it is to a height below us.
float wayDownTo(float height, Ray ray)
{
    if (curveRadius <= 0.0)
    {
        return (height - ray.from.y) / ray.way.y;
    }
    float goal = sinh(height / curveRadius);
    float sum = ray.from.y + ray.way.y;
    float grown = (goal - sqrt(max(goal * goal - sum * (ray.from.y - ray.way.y), 0.0))) / sum;
    return curveRadius * log(max(grown, 1.0));
}

// A place on it in flat coordinates, and how fast it gets higher there.
vec3 placeOn(Ray ray, float away, out float rising)
{
    if (curveRadius <= 0.0)
    {
        rising = ray.way.y;
        return ray.from.xyz + away * ray.way.xyz;
    }
    float t = min(away / curveRadius, 20.0);
    vec4 point = cosh(t) * ray.from + sinh(t) * ray.way;
    float high = sqrt(1.0 + point.y * point.y);
    rising = clamp((sinh(t) * ray.from.y + cosh(t) * ray.way.y) / high, -1.0, 1.0);
    float r = max(length(point.xz), 1e-6);
    vec2 along = point.xz * asinh(r / high) / r;
    return curveRadius * vec3(along.x, asinh(point.y), along.y);
}

// Curved space grows so fast that haze is thick after a short way.
float hazeAt(float away)
{
    return curveRadius > 0.0 ? curveRadius * sinh(min(away / curveRadius, 9.0)) : away;
}
