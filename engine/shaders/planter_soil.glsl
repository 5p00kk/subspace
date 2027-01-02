// What grows in the lab's planter, and where: soil with crumbs, cushions of moss and tufts of grass. For vertex and
// fragment shaders. Joined after lab_size.glsl.

const float soilReach = planterSize + 0.01;  // of its picture, from the middle; must match raster_renderer.cpp
const float lowestSoil = 0.20;
const float highestSoil = 0.40;

float planterRandom(vec2 cell)
{
    cell = fract(cell * vec2(0.1031, 0.1137));
    cell += dot(cell, cell.yx + 33.33);
    return fract((cell.x + cell.y) * cell.x * 7.13);
}

float planterNoise(vec2 position)
{
    vec2 cell = floor(position);
    vec2 part = fract(position);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(planterRandom(cell), planterRandom(cell + vec2(1.0, 0.0)), part.x),
               mix(planterRandom(cell + vec2(0.0, 1.0)), planterRandom(cell + vec2(1.0, 1.0)), part.x), part.y);
}

float planterPatches(vec2 position)
{
    return 0.55 * planterNoise(position) + 0.30 * planterNoise(position * 2.3 + 7.0) + 0.15 * planterNoise(position * 5.9 + 3.0);
}

// From 0 to 1, how much of the soil is covered.
float mossShare(vec2 place)
{
    return smoothstep(0.47, 0.57, planterPatches(place * 1.7 + 4.0) + 0.06 * (planterNoise(place * 19.0) - 0.5));
}

float grassShare(vec2 place)
{
    return smoothstep(0.40, 0.62, planterPatches(place * 1.3 + 27.0)) * smoothstep(0.12, 0.45, length(place));
}

// How high the soil is, in units above the floor, without its crumbs. It reaches the foot of the trunk.
float soilHeight(vec2 place)
{
    float away = length(place);
    float height = planterTop - 0.062 + 0.055 * exp(-4.0 * away * away);
    height += 0.034 * (planterNoise(place * 1.9 + 3.0) - 0.5) + 0.018 * (planterNoise(place * 5.3) - 0.5);
    height += 0.024 * mossShare(place) * (0.55 + 0.45 * planterNoise(place * 8.0 + 2.0));
    return mix(height, planterTop + 0.004, smoothstep(0.26, 0.08, away));
}

// Round crumbs of all sizes that lie on each other. Returns how high they are, from 0 to 1, and a random number for
// the one on top.
vec2 crumbsAt(vec2 position)
{
    vec2 cell = floor(position);
    vec2 best = vec2(0.0);
    for (int i = 0; i < 9; ++i)
    {
        vec2 other = cell + vec2(float(i % 3 - 1), float(i / 3 - 1));
        float number = planterRandom(other + 17.0);
        vec2 way = position - other - vec2(planterRandom(other), planterRandom(other + 51.0));
        way *= mat2(1.0, 0.5 * number, -0.4 * number, 1.0 + 0.5 * number);  // they are not quite round
        float size = 0.45 + 0.50 * fract(number * 7.0);
        float height = size * sqrt(max(1.0 - dot(way, way) / (size * size), 0.0));
        best = height > best.x ? vec2(height, number) : best;
    }
    return best;
}
