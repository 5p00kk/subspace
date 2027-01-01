// The sky of the moon look: stars, and the sun behind a black disc that never moves on.
// Joined after look.glsl.

in vec2 screen;

uniform vec2 halfView;  // tangents of half the field of view, across and up
uniform vec3 cameraUp;
uniform vec3 cameraSun;
uniform vec3 planetDirection;
uniform float planetAngle;  // radians from its middle to its rim

out vec4 outColor;

// "place" is a direction that stays the same when we turn.
vec3 starsAt(vec3 place)
{
    vec3 light = vec3(0.0);
    float cells = 38.0;
    for (int i = 0; i < 2; ++i)
    {
        // At most one star in each cell, and only if all of it fits in there.
        vec3 cell = floor(place * cells);
        vec3 chance = vec3(randomIn(cell + 5.0), randomIn(cell + 37.0), randomIn(cell + 71.0));
        vec3 star = normalize(cell + 0.2 + 0.6 * chance);
        vec3 inCell = abs(star * cells - cell - 0.5);
        float kind = randomIn(cell + 113.0);
        if (kind > 0.975 && max(inCell.x, max(inCell.y, inCell.z)) < 0.44)
        {
            float size = 0.00065 + 0.00030 * pow(kind, 40.0);
            float bright = 0.02 + 0.55 * pow((kind - 0.975) / 0.025, 3.0);
            vec3 color = mix(vec3(1.0, 0.72, 0.52), vec3(0.66, 0.82, 1.0), chance.x);
            light += bright * color * exp(-pow(length(place - star) / size, 2.0));
        }
        cells *= 1.63;
    }
    return light;
}

// The band of the Milky Way, with dark dust in it.
vec3 milkyWay(vec3 place)
{
    float across = dot(place, normalize(vec3(0.55, 0.62, -0.50)));
    float band = exp(-pow(across / 0.20, 2.0));
    float clouds = 0.6 * softNoise(5.0 * place + 9.0) + 0.3 * softNoise(13.0 * place + 4.0) + 0.1 * softNoise(37.0 * place);
    float dust = exp(-pow((across + 0.10 * (clouds - 0.5)) / 0.05, 2.0)) * smoothstep(0.35, 0.60, clouds);
    return vec3(0.0042, 0.0045, 0.0055) * band * smoothstep(0.20, 0.80, clouds) * (1.0 - 0.8 * dust);
}

// A black disc in front of the sun. Only a thin ring of it is left, and its hot breath around that.
vec3 addEclipse(vec3 color, vec3 direction, vec3 up, vec3 sun)
{
    const float size = 0.062;  // radians from the middle to the rim
    if (dot(direction, sun) < 0.80)
    {
        return color;
    }
    vec3 side = normalize(cross(up, sun));
    vec2 place = vec2(dot(direction, side), dot(direction, cross(sun, side))) / size;
    float r = length(place);
    vec2 around = place / max(r, 1e-4);

    // Long, thin streamers, which breathe very slowly.
    float streamers = 0.65 * softNoise(vec3(2.6 * around, 0.030 * lookTime)) + 0.35 * softNoise(vec3(7.0 * around, 9.0 - 0.045 * lookTime));
    float beyond = max(r - 1.0, 0.0);
    vec3 corona = vec3(0.46, 0.70, 1.00) * exp(-5.0 * beyond) +
                  vec3(0.17, 0.26, 0.38) * pow(streamers, 3.0) * 2.4 * exp(-1.10 * beyond);
    color += corona * smoothstep(0.98, 1.03, r);

    // The disc is a little off the middle, so the ring is thicker on one side.
    float edge = max(fwidth(r), 1e-3);
    float inner = length(place - vec2(-0.030, 0.034));
    float disc = 1.0 - smoothstep(0.945 - edge, 0.945 + edge, inner);
    float ring = (1.0 - smoothstep(1.0 - edge, 1.0 + edge, r)) * (1.0 - disc);
    color = mix(color, vec3(0.0008, 0.0010, 0.0016), disc);
    return color + vec3(5.2, 7.2, 9.5) * ring;
}

// The glow in the air around the planet of mold, which itself is drawn on top of this.
vec3 addPlanetGlow(vec3 color, vec3 direction)
{
    float r = acos(clamp(dot(direction, planetDirection), -1.0, 1.0)) / planetAngle;
    vec3 glow = vec3(0.016, 0.012, 0.027) * exp(-2.6 * max(r - 1.0, 0.0));
    return mix(vec3(0.0), color, smoothstep(0.95, 1.10, r)) + glow;  // no stars in front of it
}

void main()
{
    vec3 direction = normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0));

    // Measure compass directions from the sun, so that they stay when we turn.
    vec3 side = normalize(cross(cameraUp, cameraSun));
    vec2 compass = vec2(dot(direction, side), dot(direction, cross(side, cameraUp)));
    float height = dot(direction, cameraUp);
    vec3 place = vec3(compass.x, height, compass.y);
    if (height < -0.35)
    {
        outColor = vec4(0.0, 0.0, 0.0, 1.0);  // always behind the ground
        return;
    }

    vec3 color = skyLight(direction, cameraUp, cameraSun);
    float clear = smoothstep(0.02, 0.30, height) * (1.0 - smoothstep(0.90, 0.99, dot(direction, cameraSun)));
    color += clear * (starsAt(place) + milkyWay(place));
    color = addEclipse(color, direction, cameraUp, cameraSun);
    color = addPlanetGlow(color, direction);
    outColor = vec4(toScreen(color), 1.0);
}
