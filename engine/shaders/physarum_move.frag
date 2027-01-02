// One step of every agent of the slime mold. Joined after physarum_random.glsl.

uniform vec2 size;
uniform sampler2D agents;
uniform sampler2D trail;
uniform sampler2D marks;    // red is not 0 where somebody is
uniform float stepLength;
uniform float sensorAngle;
uniform float sensorReach;
uniform float turn;
uniform vec4 strong;     // factors for the reach, the angle, the turn and the step on a strong trail
uniform float deposit;
uniform bool crowded;
uniform float enough;
uniform float variety;

out vec4 agent;  // see physarum_start.frag

bool isInside(vec2 place)
{
    return all(greaterThanEqual(place, vec2(0.0))) && all(lessThan(place, size));
}

float smell(vec2 place, float angle, float reach)
{
    vec2 sensor = place + reach * vec2(cos(angle), sin(angle));
    return isInside(sensor) ? min(texelFetch(trail, ivec2(sensor), 0).r, enough) : 0.0;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    uint seed = seedAt(pixel);
    vec4 before = texelFetch(agents, pixel, 0);
    vec2 place = before.xy;
    float angle = before.z;
    float moved = 0.0;

    float here = texelFetch(trail, ivec2(place), 0).r;
    vec4 factors = mix(vec4(1.0), strong, here / (here + 2.0 * deposit));
    uint own = scramble(uint(pixel.x) + scramble(uint(pixel.y)));  // always the same for this agent
    float reach = sensorReach * factors.x * pow(variety, 2.0 * random(own) - 1.0);
    float aside = sensorAngle * factors.y;
    float turned = turn * factors.z;

    // Usually only one fits into a cell. Two can still get into the same one at once, but not stay together.
    vec2 to = place + stepLength * factors.w * vec2(cos(angle), sin(angle));
    bool inside = isInside(to);
    bool sameCell = ivec2(to) == ivec2(place);
    if (inside && (sameCell || crowded || texelFetch(marks, ivec2(to), 0).r == 0.0))
    {
        place = to;
        moved = sameCell ? 0.0 : 1.0;
    }
    else
    {
        angle = 6.2831853 * random(seed);
    }

    float ahead = smell(place, angle, reach);
    float right = smell(place, angle - aside, reach);
    float left = smell(place, angle + aside, reach);
    if (ahead < right && ahead < left)
    {
        angle += random(seed) < 0.5 ? turned : -turned;
    }
    else if (ahead <= max(right, left) && right != left)
    {
        angle += left > right ? turned : -turned;
    }
    agent = vec4(place, mod(angle, 6.2831853), moved);
}
