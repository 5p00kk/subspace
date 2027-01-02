// The mold alone, as the big screen shows it, for a video. Joined after look.glsl, physarum_lab.glsl and physarum_light.glsl.

in vec2 screen;
out vec4 outColor;

void main()
{
    outColor = vec4(toScreen(1.5 * moldColor(texture(trail, screen).r)), 1.0);
}
