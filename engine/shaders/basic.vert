// The simple look's boxes and lines, with a colour in every corner.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec3 inColor;

uniform mat4 modelView;   // object -> world -> camera, combined on the CPU in doubles
uniform mat4 projection;  // camera -> screen

out vec3 color;

void main()
{
    color = inColor;

    // This works for hyperbolic space too. The GPU divides by w afterwards, and
    // dividing a hyperboloid point by w is exactly the Klein projection.
    gl_Position = projection * modelView * inPosition;
}
