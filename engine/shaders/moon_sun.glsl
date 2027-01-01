// What the sun sees in the moon look, see moon_land.hpp. Joined after project.glsl.

uniform mat3 sunFrame;  // world -> across, up and towards the sun

// How much the sun's picture covers, in units across, up and towards the sun.
vec3 sunLow()
{
    return hyperbolic ? vec3(-34.0, -12.0, -80.0) : vec3(-46.0, -10.0, -80.0);
}

vec3 sunHigh()
{
    return hyperbolic ? vec3(34.0, 22.0, 80.0) : vec3(46.0, 22.0, 80.0);
}

// Where the sun sees a point: across and up, in units, and how far that is towards the sun. All
// points on one ray of light have the same first two. In hyperbolic space the rays come from a
// point at infinity and spread out, and w is how many times closer together they are in the middle
// of the world than here.
vec4 seenBySun(vec4 point)
{
    vec3 seen = sunFrame * point.xyz;
    if (!hyperbolic)
    {
        return vec4(seen, 1.0);
    }
    float closer = max(point.w - seen.z, 1e-6);
    return vec4(unitsPerRadius * seen.xy / closer, -unitsPerRadius * log(closer), closer);
}
