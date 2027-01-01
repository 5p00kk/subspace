// Other mountains far away: snow, and rock where it is too steep. Joined after look.glsl, moon_noise.glsl
// and mountain_air.glsl.

in vec3 local;
in vec3 localNormal;

uniform vec3 eyePlace;
uniform vec3 sunPlace;  // towards the sun

out vec4 outColor;

void main()
{
    if (local.y < cloudTop)
    {
        discard;  // the clouds hide it
    }
    vec3 way = local - eyePlace;
    float away = length(way);
    vec3 direction = way / away;
    float pixel = max(length(dFdx(local.xz)), length(dFdy(local.xz)));

    // Flutes run down the slopes, so the bumps are drawn out along y.
    vec3 shape = normalize(localNormal);
    vec4 wide = steepNoise(local * vec3(1.0, 0.22, 1.0) / 11.0);
    vec4 narrow = steepNoise(local * vec3(1.0, 0.30, 1.0) / 3.6);
    float near = 1.0 - smoothstep(0.8, 3.0, pixel);
    vec3 normal = normalize(shape - 0.34 * wide.yzw * vec3(1.0, 0.2, 1.0) - 0.30 * near * narrow.yzw * vec3(1.0, 0.3, 1.0));

    // Snow lies nearly everywhere but on the walls. More of it higher up.
    float holds = shape.y + 0.16 * (wide.x - 0.5) + 0.12 * near * (narrow.x - 0.5) + 0.0009 * local.y;
    float snowy = smoothstep(0.44, 0.56, holds);
    vec3 rock = mix(vec3(0.080, 0.082, 0.095), vec3(0.170, 0.160, 0.160), narrow.x);
    vec3 color = mix(rock, vec3(0.86, 0.88, 0.92), snowy);
    float lit = smoothstep(-0.10, 0.20, dot(shape, sunPlace));  // the far side lies in its own shadow
    vec3 light = lightSurface(color, dot(normal, sunPlace), normal.y, lit, 0.9, 0.0);
    light = addClouds(light, local, 24.0, 6.0, direction, sunPlace);
    outColor = vec4(toScreen(addAir(light, 1.25 * away, direction, sunPlace)), 1.0);
}
