
// Morphing space: distances along x and z change with height y,
//
//     ds^2 = e^(2 a y) dx^2 + dy^2 + e^(2 b y) dz^2
//
// a = b      hyperbolic space
// b = 0      hyperbolic plane times a straight line (H2 x R)
// a = -b     Sol
//
// q is measured with rulers that shrink and stretch along with the space, so it
// keeps length 1. The bending below is then all there is to a straight line here.

uniform float stretchX;  // a
uniform float stretchZ;  // b

void rayChange(vec3 x, vec3 q, out vec3 dx, out vec3 dq)
{
    dx = vec3(exp(-stretchX * x.y) * q.x, q.y, exp(-stretchZ * x.y) * q.z);
    dq = vec3(-stretchX * q.x * q.y,
              stretchX * q.x * q.x + stretchZ * q.z * q.z,
              -stretchZ * q.z * q.y);
}

float chooseStep(vec3 x, float travelled)
{
    // Precision matters most close to the eye. Strong curvature needs short steps.
    float bend = max(abs(stretchX), abs(stretchZ));
    return stepSize * min(2.0 + 0.5 * travelled, 2.0 / max(bend, 0.01));
}

vec3 paintUnderGrid(vec3 color, vec2 position)
{
    return color;
}

vec3 paintOverGrid(vec3 color, vec2 position, vec2 pixel)
{
    return color;
}

vec3 floorGlow(vec2 position, vec2 pixel)
{
    return vec3(0.0);
}

vec3 skyDirection(vec3 atEye, vec3 atEnd)
{
    // In Sol, light keeps swinging up and down for ever and never settles on a final
    // direction. So the sky here is a backdrop that does not bend.
    return atEye;
}

bool hasHorizon()
{
    return false;
}
