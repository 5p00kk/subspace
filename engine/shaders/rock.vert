
// Rocks in flat and hyperbolic space. See tree.vert, which does the same for trees.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;

uniform mat4 model;
uniform mat4 modelView;
uniform mat4 projection;
uniform bool hyperbolic;
uniform float unitsPerRadius;

out vec3 local;
out vec3 localNormal;
out vec4 worldPosition;
out vec4 cameraPosition;
out vec4 worldNormal;

void main()
{
    local = inPosition.xyz;
    localNormal = inNormal.xyz;
    vec3 position = local / unitsPerRadius;
    vec4 point = vec4(position, 1.0);
    vec4 direction = vec4(localNormal, hyperbolic ? dot(localNormal, position) : 0.0);
    worldPosition = model * point;
    worldNormal = model * direction;
    cameraPosition = modelView * point;
    gl_Position = projection * cameraPosition;
}
