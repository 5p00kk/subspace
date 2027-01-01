// What stands still around us in the mountain look. Joined after project.glsl.

layout(location = 0) in vec4 inPosition;  // see mountain.hpp
layout(location = 1) in vec4 inNormal;

uniform mat4 view;
uniform mat4 projection;
uniform float curveUnits;  // the curvature radius of hyperbolic space, in units
uniform float lowered;     // everything is this much lower

out vec3 local;  // in flat coordinates
out vec3 localNormal;
out vec4 worldPosition;
out vec4 cameraPosition;
out float open;

// Curved space gets so big that numbers would not be exact far away. All of that is below the clouds.
vec3 nearer(vec3 place, float radius)
{
    float away = length(place.xz);
    float most = 7.0 * radius;
    place.xz *= min(1.0, most / max(away, 1e-6));
    place.y = max(place.y, -2.2 * radius);
    return place;
}

void main()
{
    vec3 place = inPosition.xyz - vec3(0.0, lowered, 0.0);
    place = hyperbolic ? nearer(place, curveUnits) : place;
    local = place;
    localNormal = inNormal.xyz;
    open = inPosition.w;
    worldPosition = intoSpace(place);
    cameraPosition = view * worldPosition;
    gl_Position = projection * cameraPosition;
    if (bentRadius > 0.0)
    {
        vec4 seen = bend(nearer(place, bentRadius));
        cameraPosition = bentPlace(seen, cameraPosition);
        gl_Position = projection * seen;
    }
}
