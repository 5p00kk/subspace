// The walls, the floor, the ceiling and the planter in hyperbolic space. Joined after
// curved_lab.glsl.

in vec4 onSurface;
flat in ivec2 part;

out vec4 outColor;

void main()
{
    // The ceiling is made of flat pieces. Find the round one that they stand for.
    vec3 place = onSurface.xyz / onSurface.w;
    if (part.x == ceilingPart)
    {
        vec3 start = eye.xyz / eye.w;
        vec3 way = normalize(place - start);
        place = start + toCeiling(start, way) * way;
    }
    vec4 point = ontoSpace(vec4(place, 1.0));
    vec4 direction = -directionTo(point, eye);
    CurvedHit hit = CurvedHit(distanceBetween(point, eye), point, normalAt(point, part.x, part.y), part.x, part.y);

    float gloss;
    vec3 color = shadeCurvedRoom(hit, direction, hit.distance, gloss);
    float facing = -product(direction, hit.normal);
    float share = gloss * 0.75 * mirrorShare(facing);
    if (share > 0.004)
    {
        vec4 bounced = direction + 2.0 * facing * hit.normal;
        vec4 from = ontoSpace(hit.point + 0.002 / unitsPerRadius * hit.normal);
        bounced += product(bounced, from) * from;
        color = mix(color, seeInCurvedMirror(from, bounced / sqrt(product(bounced, bounced)), hit.distance), share);
    }
    outColor = vec4(toScreen(color), 1.0);
}
