// Heavy velvet that hangs in pleats. Joined after look.glsl or cinema.glsl. "across" and "up" are
// places on the cloth in units, before it is pushed aside.

// How far towards us it is, from 0 in the creases to 1. No two pleats are the same, and lower down
// they wander a little. "width" is about how wide each is.
float pleatAt(float across, float up, float width)
{
    float way = 6.2832 * across / width;
    float turn = way + 0.75 * sin(0.37 * way + 0.6) + 0.40 * sin(0.83 * way + 2.1) + 0.22 * sin(0.29 * way + 1.7 * up / width * 0.35);
    float wave = 0.5 + 0.5 * sin(turn);
    float round = 1.0 - (1.0 - wave) * (1.0 - wave);  // full outside, and narrow creases
    return clamp(0.88 * round + 0.12 * (0.5 + 0.5 * sin(2.0 * turn + 1.1 + 0.5 * sin(0.21 * way))), 0.0, 1.0);
}

// Its normal, with z towards us. "deep" is how deep the pleats are, in units, and "squeeze" how
// wide the cloth still is compared to before.
vec3 pleatNormal(float across, float up, float width, float deep, float squeeze)
{
    float e = 0.02 * width;
    float aside = (pleatAt(across + e, up, width) - pleatAt(across - e, up, width)) / (2.0 * e);
    float above = (pleatAt(across, up + e, width) - pleatAt(across, up - e, width)) / (2.0 * e);
    return normalize(vec3(-deep * aside / squeeze, -deep * above, 1.0));
}

// What velvet does with light: it drinks it up, but shines softly where we look along it.
vec3 clothLight(vec3 color, vec3 light, float facing, float pleat, float toEye)
{
    float open = mix(0.10, 1.0, pleat * pleat);  // hardly any light gets into the creases
    float sheen = pow(1.0 - clamp(abs(toEye), 0.0, 1.0), 2.5);
    return light * open * color * (0.15 + 0.85 * max(facing, 0.0)) * (0.65 + 1.5 * sheen);
}

// A tall, heavy curtain that hangs still. "place" is where on the cloth, with y up from its hem.
// Returns how full the fold is there, and how far the cloth is towards us, in units.
vec2 drapeAt(vec2 place)
{
    // Folds are nearly straight from their own weight, and lean a little where they come down.
    float free = 1.0 - smoothstep(0.0, 18.0, place.y);
    float across = place.x + free * (0.07 * sin(0.23 * place.y + 0.75 * place.x) + 0.03 * sin(0.61 * place.y + 1.90 * place.x + 1.9));

    // Small folds run into larger ones farther up, and none is as deep as the next.
    float large = pleatAt(across, place.y, 0.95);
    float small = pleatAt(across + 0.31, place.y, 0.41);
    float pleat = mix(large, 0.62 * large + 0.38 * small, 1.0 - smoothstep(0.5, 11.0, place.y + 2.5 * sin(1.3 * place.x)));
    float depth = 0.36 + 0.09 * sin(1.7 * place.x + 0.5) + 0.06 * sin(4.1 * place.x);
    return vec2(pleat, depth * pleat + 0.10 * free * sin(0.8 * place.x + 1.0));
}

vec3 drapeNormal(vec2 place, float squeeze)
{
    const float e = 0.02;
    float aside = (drapeAt(place + vec2(e, 0.0)).y - drapeAt(place - vec2(e, 0.0)).y) / (2.0 * e);
    float above = (drapeAt(place + vec2(0.0, e)).y - drapeAt(place - vec2(0.0, e)).y) / (2.0 * e);
    return normalize(vec3(-aside / squeeze, -above, 1.0));
}
