// See cave_rock.vert. Joined after cave.glsl.

in vec3 worldPlace;
in vec3 worldFacing;
in vec2 onSurface;

uniform vec4 eye;

out vec4 outColor;

void main()
{
    vec3 p = worldPlace;
    vec4 point = intoSpace(p);
    vec3 direction = -turnIntoFlat(point, directionTo(point, eye));
    float away = unitsPerRadius * distanceBetween(eye, point);
    vec3 normal = normalize(worldFacing);
    vec3 color;
    if (onSurface.x < 5.0)
    {
        // Leaves let light through, so it does not matter much which side we see.
        float number = round(onSurface.y / 4.0);
        color = mix(vec3(0.026, 0.050, 0.016), vec3(0.062, 0.088, 0.026), fract(number * 0.618));
        float lit = caveBeam(p);
        float through = abs(dot(normal, caveSunAt(point)));
        color = caveLight(color, p, vec3(0.0, 1.0, 0.0), 0.0, 1.0) + color * caveSunColor * lit * (0.35 + 0.65 * through);
    }
    else
    {
        normal *= dot(normal, direction) > 0.0 ? -1.0 : 1.0;
        normal = roughen(normal, p, 0.15 * exp(-0.06 * away));
        vec3 stone = caveRockColor(p);

        // Moss where light reaches it, most of all around the hole.
        float green = smoothstep(roofHeight - 0.5, roofHeight + 0.8, p.y) * smoothstep(0.40, 0.65, caveNoise(1.6 * p + 3.0)) * step(length(throughHole(point)), 9.0);
        stone = mix(stone, vec3(0.022, 0.034, 0.012) * (0.3 + 1.4 * caveNoise(19.0 * p)), 0.85 * green);
        color = caveLight(stone, p, normal, 1.0, onSurface.y) + wetShine(p, normal, direction, 1.0, 1.0 - 0.7 * green);
    }
    outColor = vec4(toScreen(caveAir(color, eye, directionTo(eye, point), away)), 1.0);
}
