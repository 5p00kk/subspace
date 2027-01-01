// The ground and the stones of the moon look. Joined after project.glsl and moon_place.glsl.

uniform mat4 view;
uniform mat4 projection;

out vec3 local;        // flat coordinates around its own middle
out vec3 localNormal;
out vec4 worldPosition;
out vec4 cameraPosition;
out vec4 worldNormal;
out float open;
out float hard;

void main()
{
    local = inPosition.xyz;
    localNormal = inNormal.xyz;
    open = inPosition.w;
    hard = inNormal.w;
    worldPosition = moonPoint();
    worldNormal = moonNormal(worldPosition);
    cameraPosition = view * worldPosition;
    gl_Position = projection * cameraPosition;
}
