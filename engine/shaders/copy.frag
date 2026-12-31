// Stretches the image that rays were drawn into over the window, see ray_renderer.cpp.

in vec2 screen;

uniform sampler2D image;
uniform bool smoothEdges;

out vec4 outColor;

float brightness(vec3 color)
{
    return dot(color, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec3 color = texture(image, screen).rgb;
    if (smoothEdges)
    {
        // Find edges by comparing brightness with the four diagonal neighbours, then
        // blur along the edge, never across it (a small version of FXAA).
        vec2 texel = 1.0 / vec2(textureSize(image, 0));
        float nw = brightness(texture(image, screen + texel * vec2(-1.0, 1.0)).rgb);
        float ne = brightness(texture(image, screen + texel * vec2(1.0, 1.0)).rgb);
        float sw = brightness(texture(image, screen + texel * vec2(-1.0, -1.0)).rgb);
        float se = brightness(texture(image, screen + texel * vec2(1.0, -1.0)).rgb);
        float here = brightness(color);
        float low = min(here, min(min(nw, ne), min(sw, se)));
        float high = max(here, max(max(nw, ne), max(sw, se)));
        if (high - low > max(0.04, 0.12 * high))
        {
            // The brightness slope points across the edge; turn it by 90 degrees.
            vec2 slope = vec2((ne + se) - (nw + sw), (nw + ne) - (sw + se));
            vec2 along = vec2(-slope.y, slope.x);
            float shortest = min(abs(along.x), abs(along.y)) + 0.03;
            along = clamp(along / shortest, -6.0, 6.0) * texel;
            vec3 near = 0.5 * (texture(image, screen - along / 6.0).rgb +
                               texture(image, screen + along / 6.0).rgb);
            vec3 wide = 0.5 * near + 0.25 * (texture(image, screen - along / 2.0).rgb +
                                             texture(image, screen + along / 2.0).rgb);
            float result = brightness(wide);
            color = (result < low || result > high) ? near : wide;
        }
    }
    outColor = vec4(color, 1.0);
}
