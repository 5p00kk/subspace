// See mountain_flakes.vert.

in float shine;

out vec4 outColor;

void main()
{
    float away = length(2.0 * gl_PointCoord - 1.0);
    outColor = vec4(vec3(1.0, 0.98, 0.94) * shine * (1.0 - smoothstep(0.2, 1.0, away)), 1.0);
}
