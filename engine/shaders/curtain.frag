// Joined after look.glsl, curtain_light.glsl and cloth.glsl. Places are measured from the foot of the gap.

uniform int part;
uniform vec3 eye;
uniform float light;

in vec3 onCurtain;
in vec2 cloth;
in float squeeze;

out vec4 outColor;

void main()
{
    if (part == 0)
    {
        outColor = vec4(0.0, 0.0, 0.0, 1.0);  // nothing at all can be seen in there
        return;
    }
    vec3 direction = normalize(onCurtain - eye);
    if (part == 2)
    {
        // Dark brass that only has the glow below it to mirror.
        float below = max(-cloth.y, 0.0);
        outColor = vec4(toScreen(light * curtainRed * (0.004 + 0.05 * below * below) + 0.0008), 1.0);
        return;
    }

    vec3 normal = pleatNormal(cloth.x, cloth.y, 0.36, 0.10, squeeze);
    float pleat = pleatAt(cloth.x, cloth.y, 0.36);

    // The nap of the velvet, and a hem at the bottom.
    float fine = 1.0 - smoothstep(0.002, 0.012, fwidth(cloth.x) + fwidth(cloth.y));
    float nap = mix(1.0, 0.86 + 0.28 * softNoise(cloth * vec2(190.0, 46.0)), fine) * (0.90 + 0.20 * softNoise(cloth * vec2(5.0, 1.3)));
    float seam = 1.0 - 0.55 * exp(-pow((cloth.y - 0.11) / 0.006, 2.0));

    // It glows from inside, as if there was light in the velvet. The creases are deep and stay dark.
    float facing = clamp(abs(dot(normal, direction)), 0.0, 1.0);
    float glow = mix(0.06, 1.0, pleat * pleat) * (0.45 + 0.55 * facing) * mix(1.0, 0.45, smoothstep(0.3, 3.2, cloth.y));
    vec3 color = light * 0.20 * curtainRed * glow * nap * seam + vec3(0.0010, 0.0004, 0.0005) * pleat;
    outColor = vec4(toScreen(color), 1.0);
}
