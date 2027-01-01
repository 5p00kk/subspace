// The red glow of a curtain in the dark. Joined after look.glsl.

uniform float curtainLight;  // how much it glows, from 0 to 1
uniform vec3 curtainPlace;   // the middle of its foot
uniform vec2 curtainFacing;  // along x and z, towards us

const vec3 curtainRed = vec3(1.0, 0.045, 0.030);

// What a curtain that glows sends to a place around it. It is big, so its light is soft.
vec3 curtainGlow(vec3 place, vec3 normal)
{
    if (curtainLight <= 0.0)
    {
        return vec3(0.0);
    }
    vec3 facing = vec3(curtainFacing.x, 0.0, curtainFacing.y);
    float sum = 0.0;
    for (int i = 0; i < 3; ++i)
    {
        vec3 way = curtainPlace + 0.25 * facing + vec3(0.0, 0.35 + 1.15 * float(i), 0.0) - place;
        float square = dot(way, way);
        way /= sqrt(square);
        float sent = 0.12 + 0.88 * max(-dot(way, facing), 0.0);
        sum += sent * (0.08 + 0.92 * max(dot(normal, way), 0.0)) / (2.0 + 0.33 * square);  // farther than usual: the room sends it on
    }
    return curtainLight * curtainRed * (0.42 * sum + 0.0075);
}

// The curtain as a polished floor shows it. "place" is
// where the mirrored line of sight meets it, from its foot.
vec3 curtainInFloor(vec3 place)
{
    float away = dot(place.xz, vec2(curtainFacing.y, -curtainFacing.x));
    bool meets = abs(away) < 1.62 && place.y > 0.0 && place.y < 3.2;
    return meets ? curtainLight * 0.14 * curtainRed * (0.6 + 0.4 * sin(17.0 * away)) * (0.4 + 0.25 * place.y) : vec3(0.0);
}
