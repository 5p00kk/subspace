// Draws the map for breakAt(). Joined after look.glsl.

in vec2 screen;

out vec4 outColor;

void main()
{
    vec2 over = underClouds(breakEye) + (screen - 0.5) * breakMapSize;
    vec2 wind = vec2(0.055, 0.021) * lookTime;
    vec2 bent = over * 0.145 + wind + 30.0;
    bent += 0.55 * vec2(softNoise(bent * 1.7 + 5.0), softNoise(bent * 1.7 + 19.0));
    float gaps = smoothstep(0.56, 0.76, 0.68 * softNoise(bent) + 0.32 * softNoise(mat2(1.5, 1.3, -1.3, 1.5) * bent + 11.0));

    // One of them always stays near the tree, and shines on its crown.
    vec2 wander = over - underClouds(vec3(0.0, 1.9, 0.0)) - 0.5 * vec2(sin(lookTime * 0.071), cos(lookTime * 0.053));
    float ragged = 0.55 + 0.9 * softNoise(bent * 5.0);
    float home = (0.72 + 0.28 * sin(lookTime * 0.11)) * smoothstep(3.9, 1.2, length(wander) * ragged + 0.5);
    outColor = vec4(max(gaps, home));
}
