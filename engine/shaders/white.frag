// White light over the finished picture, which closes in from the edges. Or just black.

in vec2 screen;

uniform float white;    // 0 none, 1 nothing else is left
uniform float black;     // the same for black, which is simply laid over all of it
uniform float aspect;

out vec4 outColor;

void main()
{
    float toEdge = 1.0 - min(length((screen - 0.5) * vec2(min(aspect, 1.9), 1.0)), 1.0);
    float light = smoothstep(0.0, 1.0, clamp(1.7 * white - 0.7 * toEdge, 0.0, 1.0));
    outColor = black > 0.0 ? vec4(0.0, 0.0, 0.0, black) : vec4(1.0, 1.0, 1.0, light);
}
