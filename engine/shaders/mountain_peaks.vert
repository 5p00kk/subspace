// The mountains far away. They are so far that even in curved space only their direction counts: they
// stand on the horizon, which is lower there.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;

uniform mat3 worldFromView;
uniform vec3 eyePlace;   // in flat coordinates
uniform float lower;     // how far down the horizon is, at distance 1
uniform mat4 farProjection;

out vec3 local;
out vec3 localNormal;

void main()
{
    local = inPosition.xyz;
    localNormal = inNormal.xyz;
    vec3 way = local - eyePlace;
    way.y -= lower * length(way.xz);
    gl_Position = farProjection * vec4(way * worldFromView, 1.0);
}
