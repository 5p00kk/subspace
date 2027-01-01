// What the ground and the stones of the moon look have in common. Joined after moon.glsl and
// space.glsl.

in vec3 local;
in vec3 localNormal;
in vec4 worldNormal;
in float open;
in float hard;

// Fine dust in the sunlight, which hides a little of what is far away.
vec3 addDust(vec3 color, vec4 point)
{
    float away = unitsPerRadius * distanceBetween(eye, point);
    vec3 direction = normalize(cameraPosition.xyz);
    return mix(color, skyLight(direction, cameraUp, cameraSun), 1.0 - exp(-pow(away / 85.0, 1.6)));
}

// The sun as it is in the flat coordinates of a place.
vec3 flatSun(vec4 point)
{
    return turnIntoFlat(point, directionToSun(point));
}
