// The ground and the stones of the moon look. Joined after project.glsl and moon_place.glsl.

uniform mat4 view;
uniform mat4 projection;
uniform mat4 bentModelView;  // a stone's place -> camera in bent space
uniform float bentUnits;     // the curvature radius of hyperbolic space, in units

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
    if (bentRadius > 0.0)
    {
        // Stones keep their shape, and the mountains go down behind the horizon.
        vec3 place = inPosition.xyz;
        float farthest = mostAway / bentUnits * bentRadius;
        float away = length(place.xz);
        if (away > farthest)
        {
            place = vec3(place.x * farthest / away, -1.0, place.z * farthest / away);
        }
        vec4 seen = stands ? flatten(bentModelView * vec4(place / bentRadius, 1.0)) : bend(place);
        cameraPosition = bentPlace(seen, cameraPosition);
        gl_Position = projection * seen;
    }
}
