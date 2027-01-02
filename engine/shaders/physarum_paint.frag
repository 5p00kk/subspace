// What is shown of the slime mold, see physarum_level.frag.

uniform sampler2D trail;
uniform sampler2D levels;
uniform float softness;

out vec4 outColor;

void main()
{
    vec2 sums = textureLod(levels, vec2(0.5), 20.0).rg;
    float typical = sums.y / max(sums.x, 1e-12);
    float strong = texelFetch(trail, ivec2(gl_FragCoord.xy), 0).g / max(1.25 * typical, 1e-4);
    outColor = vec4(pow(strong, softness));
}
