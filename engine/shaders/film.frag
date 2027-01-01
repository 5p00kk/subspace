// Laid over the finished picture of the ugly, jungle, cave and moon looks: film grain and dark
// corners, and in the ugly look an unsteady light.
// The result is blended as 2 * this * picture, so 0.5 changes nothing. Joined after
// look.glsl.

in vec2 screen;

uniform float aspect;

out vec4 outColor;

float grainAt(vec2 cell, float frame)
{
    vec3 p = fract(vec3(cell.xyx) * vec3(0.1031, 0.1030, 0.0973) + frame * 0.137);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

void main()
{
    // New grain 24 times a second, like film. Two sizes, so it looks clumpy, not digital.
    float frame = mod(floor(lookTime * 24.0), 997.0);
    float grain = grainAt(gl_FragCoord.xy, frame) + grainAt(gl_FragCoord.xy + 71.0, frame) - 1.0;
    float clumps = grainAt(floor(gl_FragCoord.xy / 2.0), frame + 3.0) - 0.5;

    vec2 fromMiddle = (screen - 0.5) * vec2(min(aspect, 1.9), 1.0);
    float corners = 1.0 - 0.80 * smoothstep(0.25, 1.05, length(fromMiddle));
    if (jungle)
    {
        // An old video tape: a trace of coarser grain, softer corners and faded, greenish colours.
        float coarse = grainAt(floor(gl_FragCoord.xy / 3.0), frame + 7.0) - 0.5;
        float lines = 1.0 - 0.006 * step(0.5, fract(gl_FragCoord.y / 4.0));
        corners = mix(1.0, corners, 0.55);
        outColor = vec4(vec3(0.49, 0.52, 0.47) * corners * lines *
                            (1.0 + 0.012 * grain + 0.013 * clumps + 0.015 * coarse), 1.0);
        return;
    }
    if (cave || onMoon)
    {
        outColor = vec4(vec3(0.5 * mix(1.0, corners, 0.6) * (1.0 + 0.07 * grain + 0.06 * clumps)), 1.0);
        return;
    }
    float flicker = 1.0 + 0.035 * (grainAt(vec2(3.0, 5.0), frame) - 0.5) +
                    0.03 * sin(lookTime * 1.7) * sin(lookTime * 0.61);
    outColor = vec4(vec3(0.5 * corners * flicker * (1.0 + 0.30 * grain + 0.26 * clumps)), 1.0);
}
