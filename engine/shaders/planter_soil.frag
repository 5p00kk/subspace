// Paints the soil and the moss in the lab's planter, once. Joined after look.glsl, lab_size.glsl and planter_soil.glsl.

in vec2 screen;

layout(location = 0) out vec4 outColor;    // the square root of the colour, and where the soil is between its lowest and highest
layout(location = 1) out float outHeight;  // in units, with all crumbs

vec2 bent(vec2 place, float size, float by)
{
    return place + by * (vec2(planterNoise(place * size), planterNoise(place * size + 37.0)) - 0.5);
}

void main()
{
    vec2 here = soilReach * (2.0 * screen - 1.0);
    float ground = soilHeight(here);

    // Clods, crumbs and grains.
    vec2 clod = crumbsAt(bent(here, 24.0, 0.022) * 15.0);
    vec2 crumb = crumbsAt(bent(here, 70.0, 0.008) * 39.0 + 5.0);
    vec2 grain = crumbsAt(here * 105.0 + 9.0);
    float powder = planterNoise(here * 260.0);
    float fine = smoothstep(0.35, 0.65, planterPatches(here * 2.9 + 70.0));  // in some places there are only small ones
    float clods = mix(clod.x, 0.35, 0.75 * fine);
    float soilUp = 0.017 * clods + 0.0085 * crumb.x + 0.0034 * grain.x + 0.0010 * powder;
    float soilOpen = (0.38 + 0.72 * clods) * (0.45 + 0.70 * crumb.x) * (0.60 + 0.50 * grain.x);

    // Damp, and lighter where it is dry.
    float dry = smoothstep(0.35, 0.70, planterPatches(here * 2.6 + 11.0));
    vec3 soil = mix(vec3(0.060, 0.040, 0.028), vec3(0.150, 0.106, 0.072), 0.45 * dry + 0.25 * crumb.y + 0.30 * grain.y);
    soil *= 0.85 + 0.30 * powder;

    // Bits of bark, and a few white grains of perlite, as in every bag of potting soil.
    vec2 turn = vec2(cos(6.28 * clod.y), sin(6.28 * clod.y));
    vec2 along = mat2(turn.x, -turn.y, turn.y, turn.x) * here;
    vec2 bark = crumbsAt(along * vec2(22.0, 75.0));
    float isBark = step(0.90, fract(bark.y * 31.0)) * smoothstep(0.30, 0.42, bark.x) * step(0.3, clod.x);
    soil = mix(soil, vec3(0.190, 0.115, 0.060) * (0.65 + 0.7 * planterNoise(along * vec2(60.0, 420.0))), isBark);
    soilUp += 0.004 * isBark;
    vec2 white = crumbsAt(here * 62.0 + 33.0);
    float isWhite = step(0.968, fract(white.y * 17.0)) * smoothstep(0.34, 0.44, white.x - 0.25 * powder + 0.12);
    soil = mix(soil, vec3(0.56, 0.55, 0.52) * (0.75 + 0.35 * powder), isWhite);
    soilUp += 0.004 * isWhite;
    soilOpen = mix(soilOpen, 0.95, 0.8 * max(isWhite, isBark));

    // Moss: cushions of tiny stars. They grow over the soil, and its highest clods still look out at their edges.
    vec2 star = crumbsAt(bent(here, 90.0, 0.006) * 92.0);
    vec2 leaf = crumbsAt(bent(here, 150.0, 0.004) * 210.0 + 3.0);
    float cushions = planterNoise(here * 21.0) * 0.6 + planterNoise(here * 47.0) * 0.4;
    float mossUp = 0.016 * cushions + 0.0050 * star.x + 0.0022 * leaf.x;
    float moss = smoothstep(0.42, 0.58, mossShare(here) + 0.55 * (star.x - 0.45) - 0.35 * (clods - 0.35));
    vec3 green = mix(vec3(0.050, 0.082, 0.022), vec3(0.135, 0.172, 0.046), smoothstep(0.20, 0.80, 0.6 * planterPatches(here * 3.4 + 80.0) + 0.4 * cushions));
    green = mix(green, vec3(0.185, 0.180, 0.070), 0.45 * smoothstep(0.55, 0.80, planterPatches(here * 2.2 + 120.0)));
    green *= 0.80 + 0.40 * star.y;
    green = mix(green, green * 1.35 + vec3(0.015, 0.012, 0.0), smoothstep(0.45, 0.85, leaf.x));
    float mossOpen = (0.40 + 0.75 * star.x) * (0.55 + 0.60 * leaf.x) * (0.65 + 0.50 * cushions);

    vec3 color = mix(soil * soilOpen, green * mossOpen, moss);
    color *= 1.0 - 0.35 * grassShare(here);

    // Darker at the foot of the trunk and along the case.
    vec2 toCase = planterSize - abs(here);
    color *= 1.0 - 0.60 * exp(-16.0 * max(min(toCase.x, toCase.y), 0.0));
    color *= 1.0 - 0.60 * smoothstep(0.20, 0.05, length(here));

    outHeight = ground + mix(soilUp, mossUp, moss);
    outColor = vec4(sqrt(1.55 * color), (ground - lowestSoil) / (highestSoil - lowestSoil));
}
