// The ground of the moon look. Joined after moon_air.glsl.

out vec4 outColor;

void main()
{
    vec4 point = ontoSpace(worldPosition);
    vec3 facing = normalize(localNormal);
    vec4 normal = turnIntoSpace(point, facing);
    vec2 place = local.xz;

    float sky = open;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        float distance = length(place - treePlace[tree].xz) / treePlace[tree].w;
        sky *= mix(1.0, openBeside(distance), treeShown[tree]);
    }
    vec3 toSun = flatSun(point);
    float lit = sunlightOnFloor(place, dFdx(place), dFdy(place));
    lit *= dot(facing, toSun) > -0.3 ? moonShadow(point, normal) : 0.0;
    vec3 ground = vec3(local.y, -facing.xz / max(facing.y, 0.1));
    vec3 color = drawGrid(moonAt(place, fwidth(place), ground, toSun, lit, sky), place, fwidth(place));
    outColor = vec4(toScreen(addDust(color, point)), 1.0);
}
