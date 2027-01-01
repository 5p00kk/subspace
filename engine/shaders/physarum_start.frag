// Where the agents of the slime mold begin. Joined after physarum_random.glsl.

uniform vec2 size;
uniform int start;       // must match PhysarumStart
uniform int agentCount;  // the others only wait

out vec4 agent;  // its place in cells, its direction in radians, and whether it has just moved

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    uint seed = seedAt(pixel);
    float angle = 6.2831853 * random(seed);

    // Neighbours here are neighbours on the screen as well, and mostly stay that. It makes everything several
    // times faster, as the graphics card then finds what they need close together.
    float rows = ceil(float(agentCount) / 4096.0);
    vec2 any = (vec2(pixel) + vec2(random(seed), random(seed))) / vec2(4096.0, rows);
    bool waiting = any.y >= 1.0;
    any.y = waiting ? fract(float(pixel.y) * 0.61803399 + random(seed) / rows) : any.y;
    vec2 place = any * size;
    if (!waiting && start != 0)
    {
        // About one for each cell.
        float area = float(agentCount);
        vec2 away = start == 1 ? (any - 0.5) * sqrt(area)
                               : sqrt(any.y * area / 3.1415927) * vec2(cos(6.2831853 * any.x), sin(6.2831853 * any.x));
        place = 0.5 * size + away;
    }
    agent = vec4(clamp(place, vec2(0.0), size - 0.01), angle, 0.0);
}
