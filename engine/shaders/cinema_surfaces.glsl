// The floor and the front wall of the cinema. Joined after cinema_light.glsl and cloth.glsl.

vec3 floorColor(vec3 p)
{
    vec2 place = p.xz;
    float row = rowAt(place);
    float e = 0.05;
    vec3 normal = normalize(vec3(floorHeight(place - vec2(e, 0.0)) - floorHeight(place + vec2(e, 0.0)), 2.0 * e,
                                 floorHeight(place - vec2(0.0, e)) - floorHeight(place + vec2(0.0, e))));
    float across = abs(place.x - aisleDistance * round(place.x / aisleDistance));
    float aisle = 1.0 - smoothstep(1.95, 2.0, across);
    float front = 1.0 - smoothstep(-15.3, -15.0, row);

    // A red carpet with a border and a pattern of diamonds, both too fine to see far away.
    float fine = 1.0 - smoothstep(0.02, 0.12, fwidth(row) + fwidth(across));
    float pixel = max(fwidth(row), fwidth(across));
    float fibres = roughAt(place * vec2(46.0, 40.0), 46.0 * pixel);

    // It is woven, so no line in it is quite straight.
    vec2 woven = 0.004 * vec2(fibres, roughAt(place.yx * 9.0 + 5.0, 9.0 * pixel));
    vec2 inside = abs(fract((vec2(across + row, across - row) + woven) / 0.50) - 0.5);
    float far = max(inside.x, inside.y);
    float soft = 0.012 + fwidth(far);
    float diamond = smoothstep(0.415 - soft, 0.415 + soft, far) + 0.8 * (1.0 - smoothstep(0.085 - soft, 0.085 + soft, far));
    float border = smoothstep(1.55, 1.57, across) * (1.0 - smoothstep(1.66, 1.68, across)) + smoothstep(1.72, 1.735, across) * (1.0 - smoothstep(1.755, 1.77, across));
    float inBorder = smoothstep(1.50, 1.52, across);
    float pattern = fine * mix(0.42 * diamond, 0.8 * border, inBorder) * (1.0 - front) * clamp(0.92 + 0.4 * fibres, 0.0, 1.0);
    vec3 carpet = mix(vec3(0.108, 0.0120, 0.0135), vec3(0.165, 0.102, 0.049), pattern);
    carpet *= 1.0 + 0.7 * fibres;

    // Its pile: single tufts.
    float tufts = mix(1.0, 0.74 + 0.52 * softNoise(place * vec2(95.0, 80.0)), 1.0 - smoothstep(0.004, 0.02, fwidth(row) + fwidth(across)));
    carpet *= tufts;
    float along = 1.0 - clamp(dot(normalize(eye - p), normal), 0.0, 1.0);
    carpet *= 0.85 + 0.8 * along * along * along;
    vec3 color = mix(vec3(0.026, 0.016, 0.015) * max(1.0 + 1.2 * fibres, 0.1), carpet, max(aisle, front));

    // Hardly any light gets down between the seats, or under ours. The carpet darkens towards them.
    vec3 light = screenLight(p, normal) * mix(0.20, mix(1.0, 0.55, (1.0 - front) * smoothstep(1.5, 2.0, across)), max(aisle, front));
    vec2 beside = abs(place - vec2(0.0, seatZ + 0.04)) - vec2(0.44, 0.36);
    float away = length(max(beside, 0.0)) + min(max(beside.x, beside.y), 0.0);
    light *= mix(0.10, 1.0, smoothstep(-0.16, 0.30, away));
    return color * light;
}

vec3 wallColor(vec3 p)
{
    // Velvet hangs on both sides of the screen and above it, in deep folds.
    vec2 fromMiddle = p.xy - screenMiddle.xy;
    vec2 fromPhoto = p.xy - photoMiddle.xy;
    float fine = 1.0 - smoothstep(0.15, 0.60, fwidth(p.x));
    float pleat = mix(0.55, pleatAt(p.x, p.y, 1.7), fine);
    vec3 normal = pleatNormal(p.x, p.y, 1.7, 0.45 * fine, 1.0);
    vec2 outside = max(abs(fromMiddle) - screenHalf, 0.0);
    float away = length(outside);
    vec3 glow = pictureAt(clamp(fromPhoto, -0.98 * pictureHalf(), 0.98 * pictureHalf()), 7.0);
    vec3 light = 0.55 * glow * exp(-away / 2.2) + 0.16 * wholePicture() * exp(-away / 20.0) + 0.002 * brightness;
    vec2 inwards = -normalize(fromMiddle - clamp(fromMiddle, -screenHalf, screenHalf) + 1e-4);
    float facing = 0.55 + 0.45 * dot(normal, normalize(vec3(inwards, 0.6)));
    float pixel = max(fwidth(p.x), fwidth(p.y));
    float creases = roughAt(p.xy * vec2(3.4, 0.55), 3.4 * pixel);
    vec3 color = clothLight(vec3(0.38, 0.026, 0.030) * max(1.0 + 0.4 * creases, 0.1), vec3(1.0), facing, pleat, 0.75);
    float below = screenMiddle.y - screenHalf.y - 0.5 - p.y;
    if (below > 0.0)
    {
        // A wooden stage: panels between posts, and a brass rail on top.
        float panel = abs(fract(p.x / 2.4) - 0.5) * 2.4;
        float seen = 1.0 - smoothstep(0.03, 0.15, fwidth(p.x));
        float inner = min(1.06 - panel, min(below - 0.34, 2.55 - below));  // from the panel's edge inwards
        float groove = (smoothstep(-0.05, 0.0, inner) - smoothstep(0.02, 0.09, inner)) * seen;
        float grain = softNoise(vec2(p.x * 2.0 + 7.0 * floor(p.x / 2.4), p.y * 24.0) + 1.5 * softNoise(p.xy * vec2(1.0, 3.0)));
        color = mix(vec3(0.030, 0.011, 0.006), vec3(0.062, 0.024, 0.011), grain) * (1.0 - 0.75 * groove) * (inner > 0.0 ? 1.0 : 0.75);
        color *= max(1.0 + 0.5 * roughAt(vec2(p.x * 1.4, p.y * 30.0) + 2.0, 30.0 * pixel), 0.15);  // open pores along the grain
        color = below < 0.10 ? vec3(0.20, 0.122, 0.048) * max(1.0 + 0.4 * roughAt(p.xy * vec2(1.5, 40.0), 40.0 * pixel), 0.1) : color;
        light *= 2.2 * (1.0 - 0.7 * smoothstep(1.2, 3.2, below));
    }
    vec2 frame = abs(fromMiddle) - screenHalf;
    if (max(frame.x, frame.y) < 0.0)
    {
        return vec3(0.0020) * brightness + 0.004 * wholePicture();  // what is free of the screen
    }
    return max(frame.x, frame.y) < 0.5 ? vec3(0.0006) * brightness : color * light;
}
