// Bends the hand's mesh and works out the light that reaches it. Joined after
// hand_shape.glsl.

#define BONES 17  // must match hands.cpp

layout(location = 0) in vec4 inPosition;  // see makeSkin() and makeSleeve()
layout(location = 1) in vec4 inNormal;
layout(location = 2) in uvec4 inBones;
layout(location = 3) in vec4 inWeights;

uniform mat4 bones[BONES];
uniform mat4 projection;

out vec3 atRest;  // where this was before the hand bent, so that what is drawn there sticks to it
out vec3 place;   // in the camera's frame
out vec3 facing;
out vec2 onCloth;  // along the sleeve, and around it
out float open;    // how much of the sky is unobstructed
out float sunny;   // whether the arm itself is not in the way of the sun

// Whether the sun reaches the point past the arm itself, with soft edges.
float ownShadow(vec3 p, vec3 normal)
{
    float lit = 1.0;
    float way = 0.004;
    vec3 from = p + 0.0015 * normal;
    for (int i = 0; i < 10 && way < 0.14; ++i)
    {
        float d = armDistance(from + way * cameraSun);
        lit = min(lit, 0.5 + 0.5 * d / (0.05 * way));
        if (lit <= 0.0)
        {
            return 0.0;
        }
        way += clamp(d, 0.005, 0.025);
    }
    return smoothstep(0.0, 1.0, lit);
}

void main()
{
    vec4 position = vec4(inPosition.xyz, 1.0);
    vec4 normal = vec4(inNormal.xyz, 0.0);
    place = vec3(0.0);
    facing = vec3(0.0);
    for (int i = 0; i < 4; ++i)
    {
        place += inWeights[i] * (bones[inBones[i]] * position).xyz;
        facing += inWeights[i] * (bones[inBones[i]] * normal).xyz;
    }
    facing = normalize(facing);
    onCloth = vec2(inPosition.w, inNormal.w);

    if (!cloth)
    {
        // Bones alone would squash the joints. Pull the vertex onto the real shape: the
        // slope of the distance tells which way, and is the normal once we are there.
        const vec2 e = vec2(1.0, -1.0) * 0.0006;
        int finger = int(inNormal.w + 0.5);
        for (int i = 0; i < 3; ++i)
        {
            vec4 d = vec4(skinDistance(place + e.xyy, finger), skinDistance(place + e.yyx, finger),
                          skinDistance(place + e.yxy, finger), skinDistance(place + e.xxx, finger));
            facing = normalize(e.xyy * d.x + e.yyx * d.y + e.yxy * d.z + e.xxx * d.w);
            if (i < 2)
            {
                place -= 0.25 * dot(d, vec4(1.0)) * facing;
            }
        }
    }

    atRest = inPosition.xyz;

    gl_Position = projection * vec4(place, 1.0);
    open = 1.0;
    sunny = 0.0;
    if (dot(facing, normalize(place)) > 0.35 || max(abs(gl_Position.x), abs(gl_Position.y)) > 1.15 * gl_Position.w)
    {
        return;  // on the far side or beside the screen, where nobody sees the light
    }

    // Less light gets into the gaps between the fingers.
    for (int i = 1; i <= 3; ++i)
    {
        float reach = 0.006 * float(i);
        open -= 0.30 * (1.0 - clamp(armDistance(place + reach * facing) / reach, 0.0, 1.0));
    }
    if (dot(facing, cameraSun) > -0.4)
    {
        sunny = ownShadow(place, facing);
    }
}
