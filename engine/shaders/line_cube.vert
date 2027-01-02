// The computer of the glitch look: a black cube with the screen on its front, and a keyboard.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec3 inColor;  // where it is on the screen, from 0 to 1, and 1 on that side, or 2 and more on a key that leads somewhere

out vec3 onScreen;

void main()
{
    onScreen = inColor;
    gl_Position = projection * inCamera(inPosition);
}
