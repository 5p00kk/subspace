
// The background behind flat and hyperbolic space. Joined after look.glsl.

in vec2 screen;

uniform vec2 halfView;  // tangents of half the field of view, across and up
uniform vec3 cameraUp;
uniform vec3 cameraSun;
uniform bool dunes;

out vec4 outColor;

void main()
{
    vec3 direction = normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    outColor = vec4(toScreen(skyView(direction, cameraUp, cameraSun, dunes)), 1.0);
}
