// A thread of mold, or the light in the air around it. Joined after mold.glsl.

in float across;
in float beyond;
in float thread;
in float cover;
in float glow;
in float way;
in float wide;
in vec3 worldPlace;
in vec3 cameraPlace;

uniform int tree;
uniform bool solid;

out vec4 outColor;  // already multiplied by its alpha, unless it is solid

void main()
{
    float away = length(vec2(across, beyond));
    if (glow < 0.0)
    {
        // Light in the air around a stem.
        float soft = pow(max(1.0 - away * away, 0.0), 3.0);
        outColor = vec4(moldGlow * -glow * 0.42 * soft * moldLight * nearness(tree, cameraPlace), 0.0);
        return;
    }
    float edge = 1.0 - smoothstep(2.0 * thread - 1.0, 1.0, away);
    float round = sqrt(max(1.0 - pow(min(abs(across) / thread, 1.0), 2.0), 0.0));

    // Uneven, as if something flowed inside. All patterns lie on the thread and move with it.
    float beads = 0.55 * softNoise(vec2(way * 95.0, 0.8 * across)) + 0.45 * softNoise(vec2(way * 31.0, 7.0));
    float bright = glow * (0.04 + 0.96 * round * round) * (0.45 + 1.1 * beads);
    if (solid)
    {
        // Fine fibres along the thread, stripes across its top, and grain.
        float fibres = 0.5 + 0.5 * sin(8.0 * across + 8.0 * softNoise(vec2(way * 38.0, 3.0)));
        // The stripes bend, and come and go.
        float turn = way * 6.2832 / 0.0050 + 7.0 * softNoise(vec2(way * 85.0, 1.6 * across + 11.0)) + 1.2 * across * across;
        float stripes = 0.5 + 0.5 * sin(turn);
        stripes = mix(0.5, stripes, (1.0 - smoothstep(0.8, 2.6, fwidth(turn))) * smoothstep(0.35, 0.95, round));
        stripes = mix(0.5, stripes, smoothstep(0.25, 0.75, softNoise(vec2(way * 24.0, 1.2 * across + 5.0))));
        float grain = softNoise(vec2(way * 1100.0, across * wide * 1100.0)) - 0.5;
        grain *= 1.0 - smoothstep(0.35, 1.3, fwidth(way * 1100.0) + fwidth(across * wide * 1100.0));
        bright *= (0.60 + 0.55 * fibres) * (0.72 + 0.56 * stripes) * (1.0 + 0.9 * grain);
    }
    vec3 color = moldColor(tree, bright, worldPlace, cameraPlace);
    float alpha = edge * cover * (solid ? 1.0 : 0.88);
    outColor = vec4(toScreen(color) * (solid ? 1.0 : alpha), alpha);
}
