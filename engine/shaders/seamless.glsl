// Noise that repeats, for pictures that are laid beside themselves without a seam. "place" goes from 0 to 1 over the
// picture, and "count" is how many cells fit into it, a whole number. Joined after look.glsl.

float seamlessRandom(vec2 cell, float count)
{
    cell = mod(cell, count);
    return randomIn(cell + 0.37 * count);
}

float seamlessNoise(vec2 place, float count)
{
    vec2 position = place * count;
    vec2 cell = floor(position);
    vec2 part = fract(position);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(seamlessRandom(cell, count), seamlessRandom(cell + vec2(1.0, 0.0), count), part.x),
               mix(seamlessRandom(cell + vec2(0.0, 1.0), count), seamlessRandom(cell + vec2(1.0, 1.0), count), part.x), part.y);
}

float seamlessPatches(vec2 place, float count)
{
    return 0.55 * seamlessNoise(place, count) + 0.30 * seamlessNoise(place, 2.0 * count) + 0.15 * seamlessNoise(place, 5.0 * count);
}

// Small heaps of all sizes that lie on each other. Returns how high they are, from 0 to 1, a random number for the one
// on top, and how far it is to the next one.
vec3 seamlessHeaps(vec2 place, float count)
{
    vec2 position = place * count;
    vec2 cell = floor(position);
    float highest = 0.0;
    float which = 0.0;
    float closest = 9.0;
    float next = 9.0;
    for (int i = 0; i < 9; ++i)
    {
        vec2 other = cell + vec2(float(i % 3 - 1), float(i / 3 - 1));
        float number = seamlessRandom(other + 17.0, count);
        vec2 way = position - other - vec2(seamlessRandom(other, count), seamlessRandom(other + 51.0, count));
        float away = length(way);
        next = away < closest ? closest : min(next, away);
        closest = min(closest, away);
        float size = 0.45 + 0.50 * fract(number * 7.0);
        float height = size * sqrt(max(1.0 - away * away / (size * size), 0.0));
        which = height > highest ? number : which;
        highest = max(highest, height);
    }
    return vec3(highest, which, next - closest);
}
