// Pours the mandala, once: coloured powder in heaps, with thin lines of white powder between them. From
// outside to inside: waves, petals, a band of triangles, a lotus, a palace with four gates, and a star
// with a flower around the tree. Joined after look.glsl and mountain_place.glsl.

in vec2 screen;

layout(location = 0) out vec4 outColor;    // the square root of the colour
layout(location = 1) out float outHeight;  // in units

const vec3 white = vec3(0.800, 0.770, 0.700);
const vec3 indigo = vec3(0.016, 0.030, 0.165);
const vec3 cobalt = vec3(0.018, 0.110, 0.480);
const vec3 turquoise = vec3(0.020, 0.370, 0.420);
const vec3 jade = vec3(0.030, 0.270, 0.130);
const vec3 saffron = vec3(0.800, 0.360, 0.020);
const vec3 sun2 = vec3(0.820, 0.580, 0.085);
const vec3 vermilion = vec3(0.600, 0.065, 0.018);
const vec3 wine = vec3(0.185, 0.010, 0.040);
const vec3 magenta = vec3(0.500, 0.030, 0.200);
const vec3 rose = vec3(0.720, 0.280, 0.330);

const float turnAround = 6.2831853;
const float soft = 0.0045;

vec3 color;
float height;

// Everything is poured with distances: negative inside of a shape. A heap is round at its edge.
void fill(float distance, vec3 paint)
{
    float share = 1.0 - smoothstep(-soft, soft, distance);
    color = mix(color, paint, share);
    height = mix(height, 0.004 + 0.005 * smoothstep(0.0, 0.05, -distance), share);
}

// A thin line that runs out of a funnel.
void pour(float distance, float width, vec3 paint)
{
    float beside = abs(distance) / (0.5 * width);
    float share = 1.0 - smoothstep(1.0 - soft / width, 1.0 + 2.0 * soft / width, beside);
    color = mix(color, paint, share);
    height += 0.0105 * sqrt(max(1.0 - beside * beside, 0.0));
}

// A heap that gets lighter towards its middle in three steps, with a white line around it.
void shaded(float distance, vec3 paint, float step2)
{
    fill(distance, paint * 0.50);
    fill(distance + step2, paint);
    fill(distance + 2.0 * step2, mix(paint, white, 0.42));
    fill(distance + 3.1 * step2, mix(paint, white, 0.80));
    pour(distance, 0.020, white);
}

float box(vec2 p, vec2 middle, vec2 half)
{
    vec2 beside = abs(p - middle) - half;
    return length(max(beside, 0.0)) + min(max(beside.x, beside.y), 0.0);
}

// A petal that stands on the origin and points up: round at its sides, with a tip.
float petal(vec2 p, float long, float wide)
{
    float part = clamp(p.y / long, 0.0, 1.0);
    float side = wide * pow(sin(3.14159 * pow(part, 0.62)), 0.75) * (1.0 - 0.25 * part);
    return max(max((abs(p.x) - side) * 0.82, p.y - long), -p.y);
}

// Repeats what follows "count" times around the middle. Returns the place in one of these parts, with
// y away from the middle, and the number of the part.
vec2 repeat(vec2 p, float count, float shift, out int number)
{
    float part = turnAround / count;
    float angle = atan(p.x, p.y) + shift * part;
    float which = floor(angle / part + 0.5);
    angle -= which * part;
    number = int(mod(which + count, count));
    return length(p) * vec2(sin(angle), cos(angle));
}

// Rows of round waves that cover each other, from light to dark.
void waves(vec2 p, float r)
{
    fill(-(r - 6.10), indigo);
    for (int row = 3; row >= 0; --row)
    {
        int number;
        vec2 q = repeat(p, 72.0, 0.5 * float(row), number);
        q.y -= 6.13 + 0.205 * float(row);
        vec3 paint = row == 3 ? indigo * 1.3 : row == 2 ? cobalt : row == 1 ? turquoise : mix(turquoise, white, 0.45);
        float ring = length(q) - 0.315;
        fill(max(ring, 6.10 - r), paint);
        pour(ring, 0.016, white);
        fill(max(ring + 0.10, 6.10 - r), mix(paint, white, 0.22));
        pour(ring + 0.10, 0.013, white);
        fill(max(ring + 0.20, 6.10 - r), number % 3 == 0 ? saffron : mix(paint, white, 0.55));
    }
}

void petals(vec2 p, float r)
{
    fill(r - 6.12, wine);
    for (int row = 0; row < 2; ++row)
    {
        int number;
        vec2 q = repeat(p, 64.0, row == 0 ? 0.5 : 0.0, number);
        q.y -= 5.54;
        shaded(petal(q, row == 0 ? 0.55 : 0.48, 0.265), row == 0 ? vermilion : magenta, 0.032);
    }
}

// Triangles that point in and out, with a dot in each.
void triangles(vec2 p, float r)
{
    fill(r - 5.55, indigo);
    int number;
    vec2 q = repeat(p, 80.0, 0.0, number);
    float out2 = max(abs(q.x) * 0.87 - 0.5 * (5.50 - q.y) * 0.87, 5.13 - q.y);
    fill(out2 + 0.012, number % 2 == 0 ? saffron : sun2);
    fill(length(q - vec2(0.0, 5.235)) - 0.040, vermilion);
    q = repeat(p, 80.0, 0.5, number);
    fill(length(q - vec2(0.0, 5.42)) - 0.034, mix(turquoise, white, 0.35));
    pour(r - 5.545, 0.026, white);
    pour(r - 5.115, 0.026, white);
}

// Small flowers in a field, each in a square that stands on its tip.
void flowers(vec2 p, float cell, vec3 ground, vec3 leaf, vec3 middle, float inside)
{
    vec2 turned = vec2(p.x + p.y, p.y - p.x) * 0.7071 / cell;
    vec2 q = fract(turned) - 0.5;
    vec2 edge = 0.5 - abs(q);
    float net = min(edge.x, edge.y) * cell;
    fill(inside, ground);
    fill(max(net - 0.007, inside), mix(ground, white, 0.45));
    vec2 d = abs(vec2(q.x + q.y, q.y - q.x)) * 0.7071;
    float leaves = min(length(d - vec2(0.17, 0.0)) * 1.0 - 0.10, length(d - vec2(0.0, 0.17)) - 0.10) * cell;
    fill(max(leaves, inside), leaf);
    fill(max((length(q) - 0.085) * cell, inside), middle);
}

// The palace. It is the same on all four sides, so "q" is turned until y points to the nearest one.
void palace(vec2 p, float r)
{
    vec2 q = abs(p.y) > abs(p.x) ? vec2(p.x, abs(p.y)) : vec2(p.y, abs(p.x));
    int quarter = abs(p.y) > abs(p.x) ? (p.y > 0.0 ? 2 : 0) : (p.x > 0.0 ? 1 : 3);
    const float wall = 3.30;  // half its width

    flowers(p, 0.27, indigo, turquoise, sun2, r - 5.10);

    // Half a lotus behind each wall.
    vec2 side = vec2(abs(q.x), q.y);
    for (int i = 2; i >= 0; --i)
    {
        float turn = 0.42 * float(i);
        vec2 from = vec2(abs(side.x) - 1.38, side.y - wall);
        from = vec2(abs(from.x), from.y);
        vec2 leaf = vec2(from.x * cos(turn) - from.y * sin(turn), from.x * sin(turn) + from.y * cos(turn));
        shaded(petal(leaf, 0.64 - 0.06 * float(i), 0.20), i == 0 ? rose : i == 1 ? magenta : vermilion, 0.026);
    }

    // The gates stand out of the walls, and their roofs get narrower towards the top.
    fill(box(side, vec2(0.0, 3.66), vec2(0.60, 0.44)), vermilion);
    pour(box(side, vec2(0.0, 3.66), vec2(0.60, 0.44)), 0.022, white);
    fill(box(side, vec2(0.0, 3.60), vec2(0.37, 0.38)), indigo);
    pour(box(side, vec2(0.0, 3.60), vec2(0.37, 0.38)), 0.018, sun2);
    fill(box(side, vec2(0.485, 3.66), vec2(0.045, 0.40)), sun2);
    for (int i = 0; i < 5; ++i)
    {
        float bar = box(side, vec2(0.0, 4.14 + 0.088 * float(i)), vec2(0.94 - 0.165 * float(i), 0.044));
        fill(bar, i == 0 ? cobalt : i == 1 ? saffron : i == 2 ? jade : i == 3 ? sun2 : vermilion);
        pour(bar, 0.014, white);
    }
    fill(length(side - vec2(0.0, 4.68)) - 0.105, saffron);
    fill(length(side - vec2(0.0, 4.68)) - 0.055, white);
    pour(length(side - vec2(0.0, 4.68)) - 0.105, 0.018, white);

    // Walls, one inside the other, and a row of pearls between them.
    float square = max(abs(p.x), abs(p.y)) - wall;
    vec3 walls[5] = vec3[5](cobalt, turquoise, sun2, saffron, vermilion);
    for (int i = 0; i < 5; ++i)
    {
        fill(square + 0.078 * float(i), walls[i]);
        pour(square + 0.078 * float(i), 0.014, white);
    }
    fill(square + 0.39, wine);
    vec2 pearls = vec2(mod(q.x + 0.055, 0.11) - 0.055, q.y - wall + 0.452);
    fill(max(length(pearls) - 0.034, square + 0.395), white);
    float inside = square + 0.515;

    // Four fields, in the colours of the four directions. They get lighter towards the middle.
    vec3 field = quarter == 0 ? sun2 : quarter == 1 ? mix(cobalt, white, 0.20) : quarter == 2 ? jade : vermilion;
    float light = smoothstep(2.8, 1.6, q.y);
    light = 0.34 * floor(light * 4.0 + 0.5) / 4.0;
    flowers(p, 0.235, mix(field * 0.80, white, light), quarter == 0 ? vermilion : quarter == 1 ? white : quarter == 2 ? sun2 : rose, quarter == 2 ? vermilion : indigo, inside);
    pour(inside, 0.026, white);
    float corner = max((abs(abs(p.x) - abs(p.y)) * 0.7071 - 0.050), inside);
    fill(corner, indigo);
    pour(corner, 0.014, white);
}

// Two squares make a star, and in it blooms a flower of many petals.
void heart(vec2 p, float r)
{
    fill(r - 2.34, wine);
    pour(r - 2.34, 0.030, white);
    int number;
    vec2 q = repeat(p, 64.0, 0.0, number);
    fill(length(q - vec2(0.0, 2.255)) - 0.046, number % 2 == 0 ? sun2 : turquoise);
    pour(r - 2.17, 0.020, white);
    fill(r - 2.165, indigo);
    vec2 turned = vec2(p.x + p.y, p.y - p.x) * 0.7071;
    float first = max(abs(p.x), abs(p.y)) - 1.52;
    float second = max(abs(turned.x), abs(turned.y)) - 1.52;
    float star = min(first, second);
    shaded(star, cobalt, 0.040);
    fill(star + 0.17, turquoise);
    pour(star + 0.17, 0.018, white);
    pour(max(first, second), 0.018, white);

    const vec3 inks[3] = vec3[3](vermilion, saffron, magenta);
    for (int row = 0; row < 3; ++row)
    {
        q = repeat(p, 16.0, 0.5 * float(row), number);
        q.y -= 1.20;
        shaded(petal(q, 0.66 - 0.13 * float(row), 0.250 - 0.018 * float(row)), inks[row], 0.027);
    }
    fill(r - 1.46, indigo);
    pour(r - 1.46, 0.022, white);
    q = repeat(p, 32.0, 0.0, number);
    fill(length(q - vec2(0.0, 1.405)) - 0.028, white);
}

void main()
{
    // Everything here is drawn for a radius of 7.2, and then made smaller.
    const float drawnRadius = 7.2;
    vec2 whole = (screen * 2.0 - 1.0) * mandalaReach * drawnRadius / mandalaRadius;

    // A steady hand poured it, but the edge of powder is never quite exact.
    vec2 cell = gl_FragCoord.xy;
    vec2 chance = vec2(randomIn(cell), randomIn(cell + 137.0)) - 0.5;
    vec2 p = whole + 0.009 * chance;
    p += 0.007 * (vec2(softNoise(whole * 9.0), softNoise(whole * 9.0 + 50.0)) - 0.5) + 0.005 * (vec2(softNoise(whole * 41.0), softNoise(whole * 41.0 + 50.0)) - 0.5);

    float r = length(p);
    color = white;
    height = 0.0;
    waves(p, r);
    petals(p, r);
    triangles(p, r);
    palace(p, r);
    heart(p, r);
    pour(r - 7.13, 0.045, white);

    float left = 1.0 - smoothstep(7.15, 7.17, r);

    // No two handfuls have quite the same colour.
    color *= 0.94 + 0.12 * softNoise(whole * 3.4 + 40.0);
    height += 0.0035 * softNoise(whole * 34.0) + 0.0025 * randomIn(cell + 5.0);
    color = mix(vec3(0.12), color, left) * (0.85 + 0.30 * softNoise(whole * 60.0));
    outColor = vec4(sqrt(color), 1.0);
    outHeight = height * left * mandalaRadius / drawnRadius;
}
