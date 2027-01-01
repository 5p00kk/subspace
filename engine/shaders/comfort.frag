// A dot in the middle that never moves, and dark edges while the view does. Laid over the finished picture.

uniform vec2 pictureSize;
uniform float dotBrightness;  // from 0 to 1
uniform float edges;          // the same, for how dark they are

in vec2 screen;
out vec4 outColor;  // already multiplied with its alpha

void main()
{
    // 0 in the middle and 1 in the corners. Full at the corners only, and never anything in the middle.
    float away = length(2.0 * screen - 1.0) / sqrt(2.0);
    float dark = edges * smoothstep(0.38, 0.98, away);

    // Dark areas would show steps otherwise.
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    dark = clamp(dark + (dark > 0.0 ? (noise - 0.5) / 255.0 : 0.0), 0.0, 1.0);

    // Bright with a dark ring, so that it is seen on snow as well as at night.
    float size = max(pictureSize.y / 1440.0, 0.5);
    float reach = length(gl_FragCoord.xy - 0.5 * pictureSize) / size;
    float core = dotBrightness * (1.0 - smoothstep(4.5, 6.5, reach));
    float ring = 0.6 * dotBrightness * (1.0 - smoothstep(6.5, 12.0, reach));
    float around = max(dark, ring);
    outColor = vec4(vec3(0.95 * core), core + around * (1.0 - core));
}
