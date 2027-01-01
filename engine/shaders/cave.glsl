// Light in the cave look, and the damp air that shows it. Joined after trees.glsl and
// cave_shape.glsl.

uniform sampler2D caveMap;        // see makeCaveMap()
uniform sampler3D caveNoiseCube;
const float caveMapReach = 6.0;  // units

const vec3 caveSunColor = vec3(4.6, 2.95, 1.60);
const vec3 caveSkyColor = vec3(0.32, 0.56, 0.95);

// Where the light that gets to a point came through the hole, from its middle.
vec2 throughHole(vec3 p)
{
    return p.xz + caveSlant * (aimHeight - p.y);
}

// 1 inside the hole and 0 outside, "soft" units wide.
float holeAt(vec2 q, float soft)
{
    float r = length(q);
    if (r > 1.4 * holeSize)
    {
        return 0.0;
    }
    return 1.0 - smoothstep(-soft, soft, textureLod(caveMap, q / (2.0 * caveMapReach) + 0.5, 0.0).r);
}

// Smooth noise from 0 to 1, about one bump per unit.
float caveNoise(vec2 place)
{
    return textureLod(caveMap, place / 32.0, 0.0).g;
}

// The same in three dimensions.
float caveNoise(vec3 place)
{
    vec3 cell = floor(place);
    vec3 part = place - cell;
    part = part * part * (3.0 - 2.0 * part);
    return textureLod(caveNoiseCube, (cell + part + 0.5) / 32.0, 0.0).r;
}

// Whether the sun gets here, past the edge of the hole. The farther below, the softer.
float caveBeam(vec3 p)
{
    return holeAt(throughHole(p), 0.06 + 0.028 * max(roofHeight - p.y, 0.0));
}

// It gets darker farther in, until there is nothing left to see. Must match caveEnd in cave.hpp.
float caveDepth(vec3 p)
{
    return 1.0 - smoothstep(11.0, 21.0, length(p.xz));
}

// All the light on a surface. "lit" is 0 in the shadow of a tree, and "open" how much of the
// other light gets there.
vec3 caveLight(vec3 color, vec3 p, vec3 normal, float lit, float open)
{
    vec3 light = caveSunColor * lit * caveBeam(p) * max(dot(normal, caveSun), 0.0);

    // The blue sky in the hole.
    vec3 way = vec3(caveSlant.x * (roofHeight - aimHeight), roofHeight + 0.6, caveSlant.y * (roofHeight - aimHeight)) - p;
    float square = dot(way, way);
    float distance = sqrt(square);
    float seen = max(dot(normal, way) / distance + 0.15, 0.0) / 1.15 * clamp(way.y / distance, 0.05, 1.0);
    light += caveSkyColor * open * seen * 48.0 / (square + 10.0);

    // What the bright floor around the plant sends back.
    way = vec3(0.6, 0.2, 1.6) - p;
    square = dot(way, way);
    distance = sqrt(square);
    seen = max(dot(normal, way) / distance + 0.25, 0.0) / 1.25 * clamp(-way.y / distance + 0.25, 0.0, 1.0);
    light += vec3(0.80, 0.58, 0.38) * open * seen * 8.0 / (square + 9.0);
    return color * (light + vec3(0.007, 0.013, 0.022) * open) * caveDepth(p);
}

// The tint of rock: gray limestone, darker where water runs down, with pale crusts and grit.
vec3 caveRockColor(vec3 p)
{
    float large = 0.6 * caveNoise(0.55 * p) + 0.4 * caveNoise(1.7 * p + 5.0);
    float fine = 0.40 * caveNoise(6.0 * p) + 0.32 * caveNoise(17.0 * p) + 0.28 * caveNoise(51.0 * p);
    float streaks = 0.6 * caveNoise(vec3(3.1, 0.22, 3.1) * p + 9.0) + 0.4 * caveNoise(vec3(9.0, 0.5, 9.0) * p);
    vec3 color = mix(vec3(0.050, 0.046, 0.042), vec3(0.165, 0.152, 0.134), smoothstep(0.25, 0.75, large));
    color = mix(color, vec3(0.260, 0.245, 0.215), 0.55 * smoothstep(0.60, 0.80, caveNoise(2.3 * p + 17.0)));
    color = mix(color, vec3(0.024, 0.024, 0.025), 0.75 * smoothstep(0.50, 0.72, streaks));
    return color * (0.25 + 1.5 * fine);
}

float caveBumps(vec3 p)
{
    return caveNoise(4.0 * p) + 0.42 * caveNoise(11.0 * p) + 0.17 * caveNoise(31.0 * p);
}

// A rougher surface than the triangles have.
vec3 roughen(vec3 normal, vec3 p, float amount)
{
    const vec2 e = vec2(0.012, 0.0);
    vec3 slope = vec3(caveBumps(p + e.xyy), caveBumps(p + e.yxy), caveBumps(p + e.yyx)) - caveBumps(p);
    slope /= e.x;
    return normalize(normal - amount * (slope - normal * dot(slope, normal)));
}

// The bit of evening sky that can be seen through the hole.
vec3 caveSky(vec3 direction)
{
    float toSun = max(dot(direction, caveSun), 0.0);
    vec3 color = mix(vec3(0.62, 0.62, 0.95), vec3(0.20, 0.36, 0.86), smoothstep(0.35, 0.95, direction.y));
    color = mix(color, vec3(1.55, 0.80, 0.42), pow(toSun, 9.0));
    color += vec3(3.0, 1.6, 0.6) * pow(toSun, 90.0) + vec3(9.0, 6.0, 3.0) * smoothstep(0.9990, 0.9994, toSun);
    float cloud = caveNoise(6.0 * direction.xz / direction.y + 3.0) * 0.6 + caveNoise(15.0 * direction.xz / direction.y) * 0.4;
    return mix(color, vec3(1.5, 0.85, 0.70), 0.5 * smoothstep(0.50, 0.80, cloud)) * smoothstep(0.16, 0.28, direction.y);
}

// What a surface mirrors: the hole, or nothing. "blur" is 0 for still water.
vec3 caveMirror(vec3 p, vec3 direction, float blur)
{
    if (direction.y < 0.05)
    {
        return vec3(0.0);
    }
    float far = (roofHeight + 1.0 - p.y) / direction.y;
    vec2 there = p.xz + direction.xz * far - caveSlant * (roofHeight - aimHeight);
    return holeAt(there, 0.25 + blur * far) * caveSky(direction) * caveDepth(p);
}

// The shine of a film of water: the hole in it, and glints of the sun.
vec3 wetShine(vec3 p, vec3 normal, vec3 direction, float lit, float wet)
{
    vec3 bounced = reflect(direction, normal);
    float share = 0.03 + 0.97 * pow(1.0 - clamp(dot(normal, -direction), 0.12, 1.0), 5.0);
    float glint = pow(max(dot(bounced, caveSun), 0.0), 160.0) * lit * caveBeam(p);
    return wet * share * (2.2 * caveMirror(p, bounced, 0.14) + 14.0 * caveSunColor * glint);
}

// Everything between us and a surface: the rays of the sun, and a blue haze below the hole.
vec3 caveAir(vec3 color, vec3 from, vec3 to)
{
    vec3 way = to - from;
    float distance = length(way);
    vec3 direction = way / distance;
    color *= exp(-0.022 * distance);

    // Light spreads from the hole, and the haze sends some of it to us. This sum has a formula.
    vec3 lamp = vec3(caveSlant.x * (roofHeight - aimHeight), roofHeight - 1.0, caveSlant.y * (roofHeight - aimHeight));
    vec3 toLamp = lamp - from;
    float along = dot(toLamp, direction);
    float beside = sqrt(max(dot(toLamp, toLamp) - along * along, 0.0) + 3.0);
    float glow = (atan((distance - along) / beside) + atan(along / beside)) / beside;
    color += vec3(0.034, 0.076, 0.142) * glow;

    // Only the part of our view that is inside the light counts.
    vec2 q = throughHole(from);
    vec2 move = direction.xz - caveSlant * direction.y;
    const float around = 1.32 * holeSize;
    float a = dot(move, move);
    float b = dot(q, move);
    float inside = b * b - a * (dot(q, q) - around * around);
    if (inside <= 0.0)
    {
        return color;
    }
    float start = max((-b - sqrt(inside)) / a, 0.0);
    float end = min((-b + sqrt(inside)) / a, distance);
    if (direction.y > 0.0)
    {
        end = min(end, (roofHeight + 2.5 - from.y) / direction.y);
    }
    if (end <= start)
    {
        return color;
    }
    const int steps = 10;
    float size = (end - start) / float(steps);
    float dither = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float sum = 0.0;
    for (int i = 0; i < steps; ++i)
    {
        vec3 p = from + (start + (float(i) + dither) * size) * direction;
        vec2 there = throughHole(p);
        float light = holeAt(there, 0.10 + 0.03 * max(roofHeight - p.y, 0.0));

        // Leaves and rock at the edge split it into rays. Those stay the same all the way down.
        float rays = 0.65 * caveNoise(1.5 * there + vec2(0.05 * lookTime, 7.0)) + 0.35 * caveNoise(4.3 * there - 0.08 * lookTime);
        light *= 0.25 + 2.2 * smoothstep(0.34, 0.74, rays);

        light *= 0.70 + 0.6 * caveNoise(0.9 * p.xz + vec2(0.7, -0.5) * p.y + vec2(0.10, 0.06) * lookTime);
        sum += light;
    }
    float toSun = max(dot(direction, caveSun), 0.0);
    vec3 tint = mix(vec3(0.50, 0.52, 0.56), vec3(1.05, 0.72, 0.42), 0.35 + 0.65 * smoothstep(-0.2, 0.8, toSun));
    return color + tint * sum * size * 0.034 * (0.65 + 1.5 * pow(toSun, 4.0));
}
