// A berry: a square that faces the camera, on which the fragment shader paints a ball.

layout(location = 0) in vec4 berry;  // middle and radius
layout(location = 1) in float inShade;

uniform mat4 model;
uniform mat4 modelView;
uniform mat4 projection;
uniform float scale;
uniform float yaw;

out vec2 onBall;
out vec3 middle;  // in the camera's frame
out vec3 worldPlace;
flat out float radius;
flat out float shade;
flat out vec3 seed;

void main()
{
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    float c = cos(yaw);
    float s = sin(yaw);
    vec3 place = scale * vec3(c * berry.x + s * berry.z, berry.y, -s * berry.x + c * berry.z);
    middle = (modelView * vec4(place, 1.0)).xyz;
    worldPlace = (model * vec4(place, 1.0)).xyz;
    radius = scale * berry.w;
    shade = inShade;
    seed = vec3(shade * 61.0, shade * 17.0, shade * 37.0);
    onBall = 1.15 * corners[gl_VertexID];

    // Square to the line of sight, not to the screen.
    vec3 ahead = normalize(middle);
    vec3 right = normalize(cross(ahead, vec3(0.0, 1.0, 0.0)));
    vec3 up = cross(right, ahead);
    vec3 corner = middle + radius * (onBall.x * right + onBall.y * up);
    gl_Position = projection * vec4(corner, 1.0);
}
