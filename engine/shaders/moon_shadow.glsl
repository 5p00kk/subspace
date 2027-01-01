// Shadows in the moon and mountain looks. Sharp where they begin and softer far away, because what is left of
// the sun is wide. Joined after look.glsl and moon_sun.glsl.

uniform sampler2D sunMap;

// How much of the sun can be seen from a point, from 0 to 1. "facing" is the way the surface faces
// there, without its small bumps. Both as in geometry.hpp.
float moonShadow(vec4 point, vec4 facing)
{
    if (!onMoon && !onMountain)
    {
        return 1.0;
    }
    point = ontoSpace(point + 0.02 / unitsPerRadius * facing);
    vec4 seen = seenBySun(point);
    vec3 low = sunLow();
    vec3 size = sunHigh() - low;
    vec2 middle = (seen.xy - low.xy) / size.xy;
    if (min(middle.x, middle.y) < 0.005 || max(middle.x, middle.y) > 0.995)
    {
        return 1.0;
    }

    // The sun only just grazes the ground. So nearby places on it have quite another distance,
    // which must not count as being in the way.
    const float e = 0.05;
    vec4 along = seenBySun(ontoSpace(point + e / unitsPerRadius * facing));
    vec3 tilt = vec3((along.xy - seen.xy) * seen.w, along.z - seen.z) / e;
    vec2 slope = clamp(-tilt.xy / max(tilt.z, 0.06), vec2(-12.0), vec2(12.0));
    vec2 scale = 1.0 / (seen.w * size.xy);
    float bias = hyperbolic ? 0.16 : 0.10;
    float turn = 6.2832 * fract(52.9829 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.00584))));

    // First find out how far away the things are that hide the sun.
    float gaps = 0.0;
    float hidden = 0.0;
    for (int i = 0; i < 6; ++i)
    {
        float angle = turn + 2.39996 * float(i);
        vec2 beside = 0.26 * sqrt((float(i) + 0.2) / 6.0) * vec2(cos(angle), sin(angle));
        float there = low.z + size.z * (1.0 - textureLod(sunMap, middle + beside * scale, 0.0).r);
        float gap = there - seen.z - dot(slope, beside) - bias - 0.9 * length(beside);
        gaps += max(gap, 0.0);
        hidden += step(0.0, gap);
    }
    if (hidden < 0.5)
    {
        return 1.0;
    }

    float wide = clamp(0.022 * gaps / hidden, 0.018, 0.42);
    float lit = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        float angle = turn + 2.39996 * float(i);
        vec2 beside = wide * sqrt((float(i) + 0.5) / 9.0) * vec2(cos(angle), sin(angle));
        float there = low.z + size.z * (1.0 - textureLod(sunMap, middle + beside * scale, 0.0).r);
        lit += step(there - seen.z - dot(slope, beside) - bias - 0.9 * length(beside), 0.0);
    }
    return lit / 9.0;
}
