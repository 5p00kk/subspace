// How steep a picture of heights is along both of its sides.

uniform sampler2D heights;
uniform float reach;  // in units, from its middle to its sides
uniform bool repeats;  // it is laid beside itself

out vec2 outSlope;

void main()
{
    ivec2 here = ivec2(gl_FragCoord.xy);
    ivec2 size = textureSize(heights, 0);
    ivec2 low = repeats ? (here + size - 1) % size : max(here - 1, 0);
    ivec2 high = repeats ? (here + 1) % size : min(here + 1, size - 1);
    vec2 rise = vec2(texelFetch(heights, ivec2(high.x, here.y), 0).r - texelFetch(heights, ivec2(low.x, here.y), 0).r,
                     texelFetch(heights, ivec2(here.x, high.y), 0).r - texelFetch(heights, ivec2(here.x, low.y), 0).r);
    outSlope = rise * float(size.x) / (4.0 * reach);
}
