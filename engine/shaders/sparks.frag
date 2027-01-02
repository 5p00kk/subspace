// Added to what is there already. Joined after look.glsl.

in float heat;
in float across;

out vec4 outColor;

void main()
{
    vec3 color = mix(vec3(1.0, 0.30, 0.04), vec3(0.85, 0.95, 1.0), smoothstep(0.45, 0.95, heat));
    outColor = vec4(1.6 * color * smoothstep(0.0, 0.35, heat) * (1.0 - across * across), 1.0);
}
