// Paints the stones around the mandala, once. Joined after look.glsl, moon_noise.glsl and mountain_place.glsl.

in vec2 screen;

layout(location = 0) out vec4 outColor;    // the square root of the colour, and how much snow wants to lie there
layout(location = 1) out float outHeight;  // in units

// Cobblestones in rings around the mandala, each one of its own width.
struct Cobble
{
    vec2 number;
    vec2 inside;    // from its middle, in units
    float outside;  // how far it is from its edge, negative on it
};

Cobble cobbleAt(vec2 place)
{
    const float row = 0.47;
    // Nobody laid them quite straight, except right at the mandala.
    place += 0.045 * smoothstep(0.1, 0.9, length(place) - mandalaRadius) * steepNoise(place * 0.9).yz;
    float r = length(place);
    float ring = floor((r - mandalaRadius) / row);
    float middle = mandalaRadius + row * (ring + 0.5);
    float count = floor(6.2832 * middle / 0.56);
    float size = 6.2832 * middle / count;
    float around = (atan(place.y, place.x) / 6.2832 + 0.5) * count + 7.3 * randomIn(vec2(ring, 5.0));

    // The joints are not evenly spread.
    float which = floor(around);
    float low = which + 0.42 * (randomIn(vec2(mod(which, count), ring)) - 0.5);
    float high = which + 1.0 + 0.42 * (randomIn(vec2(mod(which + 1.0, count), ring)) - 0.5);
    if (around < low)
    {
        which -= 1.0;
        high = low;
        low = which + 0.42 * (randomIn(vec2(mod(which, count), ring)) - 0.5);
    }
    else if (around > high)
    {
        which += 1.0;
        low = high;
        high = which + 1.0 + 0.42 * (randomIn(vec2(mod(which + 1.0, count), ring)) - 0.5);
    }
    Cobble cobble;
    cobble.number = vec2(mod(which, count), ring);
    cobble.inside = vec2((around - 0.5 * (low + high)) * size, r - middle);
    vec2 beside = abs(cobble.inside) - 0.5 * vec2((high - low) * size, row) + 0.020 + 0.11;
    cobble.outside = length(max(beside, 0.0)) + min(max(beside.x, beside.y), 0.0) - 0.11;
    cobble.outside += 0.034 * (quickNoise(place * 8.0) - 0.5) + 0.014 * (quickNoise(place * 27.0) - 0.5);
    return cobble;
}

// They are round at their edges, worn on top, and no two lie at the same angle.
float cobbleHeight(vec2 place, Cobble cobble)
{
    float part = clamp(-cobble.outside / 0.13, 0.0, 1.0);
    vec2 tilt = vec2(randomIn(cobble.number + 3.0), randomIn(cobble.number + 19.0)) - 0.5;
    float top = 0.042 * sqrt(part * (2.0 - part)) + 0.10 * dot(tilt, cobble.inside) * part;
    top += part * (0.020 * quickNoise(place * 6.0) + 0.0075 * quickNoise(place * 24.0));
    float fine = quickNoise(place * 85.0);
    top -= part * 0.0045 * smoothstep(0.60, 0.80, fine);  // small pits
    return top + (1.0 - part) * 0.004 * fine;             // gravel in the joints
}

vec3 cobbleColor(vec2 place, Cobble cobble)
{
    // Granite, mostly gray. Some are warmer, and some nearly blue.
    float kind = randomIn(cobble.number + 41.0);
    vec3 color = mix(vec3(0.150, 0.152, 0.162), vec3(0.285, 0.280, 0.278), randomIn(cobble.number + 7.0));
    color *= kind < 0.22 ? vec3(1.14, 0.98, 0.86) : kind > 0.80 ? vec3(0.82, 0.96, 1.16) : vec3(1.0);
    color *= 0.72 + 0.34 * quickNoise(place * 5.0 + 9.0) + 0.24 * quickNoise(place * 19.0);

    // Thin veins run through a few of them.
    float vein = abs(quickNoise(place * 4.3 + 60.0 * kind) - 0.5);
    color = mix(color, vec3(0.42, 0.42, 0.43), 0.55 * step(0.62, randomIn(cobble.number + 77.0)) * (1.0 - smoothstep(0.006, 0.030, vein)));

    // Feet have polished the tops, and dirt collects at the edges.
    const float wide = 0.010;
    color *= mix(0.55, 1.08, smoothstep(0.0, 0.11, -cobble.outside));
    vec3 gravel = mix(vec3(0.050, 0.046, 0.044), vec3(0.120, 0.108, 0.098), quickNoise(place * 62.0));
    return mix(color, gravel, smoothstep(-wide, 0.35 * wide, cobble.outside));
}

void main()
{
    vec2 place = (screen * 2.0 - 1.0) * courtReach;
    Cobble cobble = cobbleAt(place);
    float deep = smoothstep(-0.05, 0.01, cobble.outside);

    // Thin snow fills the joints first, and farther out it covers everything.
    vec2 blown = vec2(0.86 * place.x + 0.51 * place.y, 0.86 * place.y - 0.51 * place.x);
    float patches = 0.55 * quickNoise(blown * vec2(0.45, 0.95) + 5.0) + 0.28 * quickNoise(blown * vec2(1.6, 3.4)) + 0.17 * quickNoise(blown * vec2(6.0, 11.0));
    float snow = patches + 0.50 * smoothstep(mandalaRadius + 1.6, courtRadius + 0.3, length(place)) - 0.07 + 0.13 * deep;

    vec3 color = cobbleColor(place, cobble) * (1.0 - 0.35 * deep);  // less light gets down there
    outColor = vec4(sqrt(color), snow);
    outHeight = cobbleHeight(place, cobble);
}
