// The cave's ceiling, its stones and hanging plants, see cave.cpp. Joined after project.glsl.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;

uniform mat4 view;
uniform mat4 projection;

out vec3 worldPlace;
out vec3 worldFacing;
out vec2 onSurface;

invariant gl_Position;  // it is drawn twice and must land on the same spot

void main()
{
    worldPlace = inPosition.xyz;
    worldFacing = inNormal.xyz;
    onSurface = vec2(inNormal.w, inPosition.w);
    gl_Position = projection * (bentRadius > 0.0 ? bend(worldPlace) : view * intoSpace(worldPlace));
}
