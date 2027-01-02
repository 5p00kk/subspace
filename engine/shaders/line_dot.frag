in vec2 way;
flat in float light;

out vec4 outColor;

void main()
{
    float off = dot(way, way);
    if (off > 1.0)
    {
        discard;
    }
    outColor = vec4(vec3(light * (0.45 + 0.55 * sqrt(1.0 - off))), 1.0);  // darker at the edge, so that it is round
}
