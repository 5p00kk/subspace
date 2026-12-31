
// Wind space: light moves at speed 1 through a medium that is itself moving with
// velocity W, like sound in a gale. We follow it backwards in time from the eye:
//
//     dx/dt = q/|q| - W(x)          light speed, minus the drift of the wind
//     dq/dt = gradient of (q . W)   wind differences turn the wavefront
//
// The eye sees along the wavefront direction q, as any lens does.

uniform float swirl;
uniform float pull;
uniform float core;
uniform bool showWind;

// The wind is horizontal, so it only involves (x, z). See whirlpool.hpp for its shape.
float windProfile(vec2 r)
{
    return 2.0 * core / (dot(r, r) + core * core);
}

vec2 windShape(vec2 r)
{
    return swirl * vec2(r.y, -r.x) - pull * r;
}

vec2 windAt(vec2 r)
{
    return windProfile(r) * windShape(r);
}

// The two equations above.
void rayChange(vec3 x, vec3 q, out vec3 dx, out vec3 dq)
{
    vec2 r = x.xz;
    float profile = windProfile(r);
    vec2 shape = windShape(r);

    dx = normalize(q);
    dx.xz -= profile * shape;

    // Product rule: the profile changes with r, and so does the shape.
    vec2 profileGradient = -2.0 * r * profile / (dot(r, r) + core * core);
    vec2 shapeGradient = swirl * vec2(-q.z, q.x) - pull * q.xz;
    dq = vec3(0.0);
    dq.xz = profileGradient * dot(q.xz, shape) + profile * shapeGradient;
}

float chooseStep(vec3 x, float travelled)
{
    // Small steps where the wind changes quickly, long ones far away.
    return stepSize * (core + length(x.xz)) / (1.0 + length(windAt(x.xz)));
}

vec3 paintUnderGrid(vec3 color, vec2 position)
{
    if (!showWind)
    {
        return color;
    }
    // Glow with wind speed, turning red where the wind outruns light.
    float speed = length(windAt(position));
    vec3 slow = vec3(0.05, 0.22, 0.30) * min(speed, 1.0);
    vec3 fast = vec3(0.38, 0.10, 0.08);
    return color + mix(slow, fast, smoothstep(0.97, 1.03, speed));
}

vec3 paintOverGrid(vec3 color, vec2 position, vec2 pixel)
{
    if (!showWind || abs(pull) <= 1.0)
    {
        return color;
    }
    // Mark both edges of the ring that light can only cross one way.
    float spread = sqrt(pull * pull - 1.0);
    float r = length(position);
    float toEdge = min(abs(r - core * (abs(pull) - spread)), abs(r - core * (abs(pull) + spread)));
    float width = 0.04 + min(max(pixel.x, pixel.y), 0.3);
    return mix(color, vec3(1.0, 0.75, 0.2), clamp(1.5 - toEdge / width, 0.0, 1.0));
}

vec3 floorGlow(vec2 position, vec2 pixel)
{
    if (!showWind)
    {
        return vec3(0.0);
    }
    float speed = length(windAt(position));
    vec3 slow = vec3(0.004, 0.060, 0.095) * min(speed, 1.0);
    vec3 fast = vec3(0.260, 0.022, 0.012);
    vec3 glow = mix(slow, fast, smoothstep(0.9, 1.1, speed));
    return glow + paintOverGrid(vec3(0.0), position, pixel);
}

vec3 skyDirection(vec3 atEye, vec3 atEnd)
{
    return atEnd;
}

bool hasHorizon()
{
    return true;
}
