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
    curtainShine = min(color, 1.0) * curtainGlow(intoFlat(hit.point), turnIntoFlat(hit.point, hit.normal));
    float facing = -product(direction, hit.normal);
    float share = gloss * 0.75 * mirrorShare(facing);
    if (share > 0.004)
    {
        vec4 bounced = direction + 2.0 * facing * hit.normal;
        vec4 from = ontoSpace(hit.point + 0.002 / unitsPerRadius * hit.normal);
        bounced += product(bounced, from) * from;
        color = mix(color, seeInCurvedMirror(from, bounced / sqrt(product(bounced, bounced)), hit.distance), share);

        // Lines of sight are bent in flat coordinates, so we search for where this one meets it.
        if (curtainLight > 0.0)
        {
            vec4 along = bounced / sqrt(product(bounced, bounced));
            float before = 0.0;
            float behind = 30.0 / unitsPerRadius;
            vec3 place = vec3(0.0);
            for (int i = 0; i < 14; ++i)
            {
                float middle = 0.5 * (before + behind);
                place = intoFlat(cosh(middle) * from + sinh(middle) * along) - curtainPlace;
                bool reached = dot(place.xz, curtainFacing) < 0.0;
                behind = reached ? middle : behind;
                before = reached ? before : middle;
            }
            curtainShine += abs(dot(place.xz, curtainFacing)) < 0.1 ? share * curtainInFloor(place) : vec3(0.0);
        }
    }
    outColor = vec4(toScreen(color), 1.0);
}
