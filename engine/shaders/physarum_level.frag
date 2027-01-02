// For finding out how strong the trails of the slime mold are. The averages of these two are in the smallest
// mipmap, and the second divided by the first is how strong a typical trail is. Empty places do not
// count that way, and a few bright spots hardly do.

uniform sampler2D trail;

in vec2 screen;

out vec4 sums;

void main()
{
    float strong = texture(trail, screen).g;
    sums = vec4(strong * strong, strong * strong * strong, 0.0, 0.0);
}
