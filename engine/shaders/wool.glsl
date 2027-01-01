// The hair of a fluffy glove. Every layer shows a cut through the same hair, and higher up there is less
// of it. Joined after moon_noise.glsl.

uniform sampler3D woolNoise;  // small, so that looking up hair here and there stays quick, see hands.cpp

float singleHair(vec3 place)
{
    return textureLod(woolNoise, place / 32.0, 0.0).r;
}

struct Hair
{
    bool missing;  // there is none here
    float high;    // from its root to its tip
    vec3 root;     // where it grows
    vec3 tuft;     // the same for the tuft it belongs to
};

// A number for every place, which decides whether hair grows there.
float hairiness(vec3 root, float close)
{
    float hair = singleHair(root * 1250.0 + 3.0);
    return close > 0.0 ? mix(hair, singleHair(root * 4200.0 + 9.0), 0.85 * close) : hair;  // near the eyes one sees every single hair
}

float closeness(float away)
{
    return 1.0 - smoothstep(0.08, 0.22, away);
}

// "away" is how far it is from the eyes.
Hair hairAt(vec3 atRest, float away, float layer)
{
    vec4 tuft = steepNoise(atRest * 210.0);
    vec3 root = atRest + 0.0011 * layer * tuft.yzw;  // tufts lean in different directions
    float high = layer / (0.62 + 0.76 * tuft.x);
    bool missing = layer > 0.0 && hairiness(root, closeness(away)) < mix(0.30, 0.76, high);
    return Hair(missing, high, root, tuft.yzw);
}
