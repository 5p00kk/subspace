// The background behind flat and hyperbolic space. Joined after look.glsl.

in vec2 screen;

uniform vec2 halfView;  // tangents of half the field of view, across and up
uniform vec3 cameraUp;
uniform vec3 cameraSun;
uniform float dunes;

out vec4 outColor;

void main()
{
    vec3 direction = normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    vec3 color = skyView(direction, cameraUp, cameraSun, dunes) + shafts(direction, 1000.0, cameraUp, cameraSun);
    outColor = vec4(toScreen(color), 1.0);
}
