// The lab in hyperbolic space, see makeCurvedLab().

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec3 inPart;

uniform mat4 view;
uniform mat4 projection;

out vec4 onSurface;
flat out ivec2 part;

void main()
{
    onSurface = inPosition;
    part = ivec2(inPart.xy + 0.5);
    gl_Position = projection * view * inPosition;
}
