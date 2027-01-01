// Rocks in flat and hyperbolic space. See tree.vert, which does the same for trees. Joined after
// project.glsl.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;

uniform mat4 model;
uniform mat4 modelView;
uniform mat4 projection;

out vec3 local;
out vec3 localNormal;
out vec4 worldPosition;
out vec4 cameraPosition;
out vec4 worldNormal;

void main()
{
    local = inPosition.xyz;
    localNormal = inNormal.xyz;
    vec4 point = cornerInSpace(local);
    vec4 direction = facingInSpace(local, localNormal);
    worldPosition = model * point;
    worldNormal = model * direction;
    cameraPosition = modelView * point;
    gl_Position = projection * cameraPosition;
    if (bentRadius > 0.0)
    {
        vec4 seen = bend(worldPosition.xyz);
        cameraPosition = bentPlace(seen, cameraPosition);
        gl_Position = projection * seen;
    }
}
