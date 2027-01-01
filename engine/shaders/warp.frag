// The finished picture while we change to another space: a wave runs through it from where the
// fingers snapped, and it loses its colours.

in vec2 screen;

uniform sampler2D picture;
uniform float aspect;
uniform float waveAge;       // seconds since the echo
uniform float waveStrength;  // about 1 for a strong one
uniform float rush;          // about 1 at most, how much everything streaks outwards
uniform float gray;          // from 0 to 1, how much of the colours is gone

out vec4 outColor;

void main()
{
    vec2 shape = vec2(aspect, 1.0);
    vec2 way = (screen - vec2(0.5, 0.40)) * shape;
    float far = length(way);
    vec2 outwards = way / max(far, 1e-4) / shape;

    // One ring that gets wider and weaker.
    float across = (far - 1.9 * waveAge) / (0.07 + 0.16 * waveAge);
    float wave = waveStrength * exp(-across * across) * exp(-1.6 * waveAge);
    vec2 push = -0.085 * wave * outwards;

    vec3 color = vec3(0.0);
    const int count = 9;
    for (int i = 0; i < count; ++i)
    {
        float part = float(i) / float(count - 1);
        vec2 streak = -outwards * rush * far * (0.016 + 0.075 * part);
        color += texture(picture, screen + push * (0.85 + 0.3 * part) + streak).rgb / float(count);
    }

    // Like an old film, with deeper blacks.
    float bright = dot(color, vec3(0.30, 0.59, 0.11));
    bright = mix(bright, smoothstep(0.0, 1.0, bright), 0.6);
    color = mix(color, vec3(bright), gray);
    outColor = vec4(color + 0.10 * wave, 1.0);
}
