// A seat, drawn many times.

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 normalAndKind;
layout(location = 2) in vec4 seat;  // where it stands, and its turn in radians

uniform float scale;
uniform mat4 view;
uniform mat4 projection;

out vec3 worldPosition;
out vec3 worldNormal;
out vec3 local;
out vec3 localNormal;
flat out float kind;
flat out vec3 handle;  // where its small lamp is: on the side of the aisle

vec3 turned(vec3 v)
{
    float c = cos(seat.w);
    float s = sin(seat.w);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

void main()
{
    local = position;
    handle = vec3(seat.x > 0.0 ? -0.375 : 0.375, 0.675, -0.19);
    localNormal = normalAndKind.xyz;
    kind = normalAndKind.w;
    worldNormal = turned(normalAndKind.xyz);
    worldPosition = seat.xyz + scale * turned(position);
    gl_Position = projection * view * vec4(worldPosition, 1.0);
}
