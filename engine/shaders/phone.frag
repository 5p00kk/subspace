
// The "phone" in the corner of tumbling space. Where you are in that space is how
// this phone is turned. Joined after look.glsl.

in vec2 screen;

uniform mat3 phoneRotation;  // phone -> room
uniform vec3 halfSize;

out vec4 outColor;

const vec3 lightDirection = normalize(vec3(-0.5, 0.8, 0.7));

// Same colours and order as the cubes: +X -X +Y -Y +Z -Z.
const vec3 faceColors[6] = vec3[6](
    vec3(0.90, 0.30, 0.25), vec3(0.95, 0.60, 0.20), vec3(0.95, 0.90, 0.80),
    vec3(0.60, 0.35, 0.75), vec3(0.25, 0.55, 0.90), vec3(0.30, 0.75, 0.45));

void main()
{
    // Look at it straight on, from a fixed spot in the room.
    vec2 position = (screen * 2.0 - 1.0) * 1.65;
    float radius = length(position);
    float edge = fwidth(radius);
    float disc = 1.0 - smoothstep(1.6 - edge, 1.6, radius);
    vec3 color = vec3(0.012, 0.015, 0.035) + 0.10 * smoothstep(1.52, 1.57, radius);

    // Do the work in the phone's own frame, where it is an upright box.
    vec3 from = transpose(phoneRotation) * vec3(position, 5.0);
    vec3 move = transpose(phoneRotation) * vec3(0.0, 0.0, -1.0);
    move = mix(move, vec3(1e-6), lessThan(abs(move), vec3(1e-6)));
    float nearest = 1e6;

    vec3 enter = -from / move - halfSize / abs(move);
    vec3 leave = -from / move + halfSize / abs(move);
    float first = max(enter.x, max(enter.y, enter.z));
    if (first < min(leave.x, min(leave.y, leave.z)))
    {
        nearest = first;
        int axis = (first == enter.x) ? 0 : (first == enter.y) ? 1 : 2;
        vec3 normal = vec3(0.0);
        normal[axis] = -sign(move[axis]);
        vec3 hit = from + first * move;
        vec3 base = toLinear(faceColors[2 * axis + (move[axis] > 0.0 ? 1 : 0)]);

        // A dark screen on the front, with a button at one end.
        if (axis == 2 && normal.z > 0.0)
        {
            vec2 onFace = abs(hit.xy / halfSize.xy);
            if (max(onFace.x * 1.12, onFace.y) < 0.88)
            {
                base = vec3(0.02, 0.03, 0.06);
            }
            if (length(hit.xy - vec2(-0.89 * halfSize.x, 0.0)) < 0.05)
            {
                base = vec3(0.9);
            }
        }
        float facing = max(dot(phoneRotation * normal, lightDirection), 0.0);
        color = base * (0.35 + 1.3 * facing);
    }

    // The three spin axes, in the same colours as the rods.
    for (int axis = 0; axis < 3; ++axis)
    {
        vec3 center = -from;
        vec3 side = move;
        center[axis] = 0.0;
        side[axis] = 0.0;
        float a = dot(side, side);
        float b = dot(center, side);
        float c = dot(center, center) - 0.025 * 0.025;
        float inside = b * b - a * c;
        if (a > 1e-6 && inside > 0.0)
        {
            float t = (b - sqrt(inside)) / a;
            float along = from[axis] + t * move[axis];
            if (t < nearest && abs(along) < halfSize[axis] + 0.35)
            {
                nearest = t;
                vec3 rod = (axis == 0) ? vec3(0.95, 0.35, 0.35)
                         : (axis == 1) ? vec3(0.40, 0.85, 0.45) : vec3(0.40, 0.60, 1.00);
                color = toLinear(rod) * (along > 0.0 ? 1.0 : 0.35);
            }
        }
    }
    outColor = vec4(toScreen(color), disc);
}
