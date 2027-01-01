// What every look has: sky, light, mist and noise.
// Colours are linear light in here, and toScreen() converts them for display.

uniform float lookTime;  // seconds
uniform float moldGlow;  // from 0 to 1, how bright everything is in the dark look

// Without power all light is gone, except for the red glow of a curtain. All of these are 0 while
// nothing is wrong. Places are in flat coordinates, see intoFlat().
uniform float outage;         // from 0 to 1
uniform float curtainLight;      // how much it glows, from 0 to 1
uniform vec3 curtainPlace;    // the middle of its foot
uniform vec2 curtainFacing;   // along x and z, towards us
vec3 curtainShine = vec3(0.0);   // set this before toScreen()

const vec3 curtainRed = vec3(1.0, 0.045, 0.030);

const float tileSize = 6.0;  // must match geometry.hpp

vec3 toLinear(vec3 color)
{
    return pow(color, vec3(2.2));
}

vec3 toScreen(vec3 color)
{
    if (dark)
    {
        color *= moldGlow;
    }
    if (ugly)
    {
        color *= 1.45;
    }
    color = mix(color, color * vec3(0.018, 0.022, 0.031), outage) + curtainShine;

    if (onMoon)
    {
        color *= 1.5;
    }
    if (onMountain)
    {
        color *= 0.72;
    }

    // Roll off bright values the way film does, instead of clipping them.
    color = clamp(color * (2.51 * color + 0.03) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
    color = pow(color, vec3(1.0 / 2.2));

    // A trace of noise hides the bands that smooth gradients would show.
    float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    return color + (noise - 0.5) / 255.0;
}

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

// The curtain as a polished floor shows it, which the lab itself knows nothing about. "place" is
// where the mirrored line of sight meets it, from its foot.
vec3 curtainInFloor(vec3 place)
{
    float away = dot(place.xz, vec2(curtainFacing.y, -curtainFacing.x));
    bool meets = abs(away) < 1.62 && place.y > 0.0 && place.y < 3.2;
    return meets ? curtainLight * 0.14 * curtainRed * (0.6 + 0.4 * sin(17.0 * away)) * (0.4 + 0.25 * place.y) : vec3(0.0);
}

// The glow of a dusk sky, without clouds. Haze takes on this colour too. All three
// directions are unit vectors in the same frame.
vec3 skyLight(vec3 direction, vec3 up, vec3 sun)
{
    float height = max(dot(direction, up), 0.0);
    float towardSun = max(dot(direction, sun), 0.0);

    if (ugly)
    {
        // Dim reddish mist at the bottom, black above, and a blood red stain at the moon.
        vec3 mist = mix(vec3(0.0400, 0.0235, 0.0240), vec3(0.150, 0.024, 0.017), pow(towardSun, 4.0));
        vec3 gloom = mix(mist, vec3(0.0125, 0.0062, 0.0068), smoothstep(0.0, 0.30, height));
        gloom = mix(gloom, vec3(0.0028, 0.0016, 0.0019), smoothstep(0.15, 0.75, height));
        return gloom + vec3(0.140, 0.014, 0.007) * pow(towardSun, 50.0);
    }

    if (dark)
    {
        return vec3(0.0011, 0.0012, 0.0014);
    }
    if (onMoon)
    {
        // Fine dust floats above the ground and glows in the light of the sun. Above it is black.
        vec3 dust = mix(vec3(0.0065, 0.0080, 0.0100), vec3(0.020, 0.033, 0.054), pow(towardSun, 9.0));
        vec3 thin = mix(vec3(0.0014, 0.0018, 0.0026), vec3(0.007, 0.013, 0.024), pow(towardSun, 9.0));
        vec3 glow = mix(dust, thin, smoothstep(0.0, 0.15, height));
        glow = mix(glow, vec3(0.0004, 0.0005, 0.0008), smoothstep(0.04, 0.35, height));
        return glow + vec3(0.030, 0.054, 0.092) * pow(towardSun, 90.0);
    }
    if (lab)
    {
        return mix(vec3(0.55, 0.57, 0.59), vec3(1.10, 1.14, 1.18), smoothstep(0.0, 0.8, height));
    }
    if (jungle)
    {
        // An overcast sky: pale, greenish mist below and darker clouds above.
        vec3 gray = mix(vec3(0.215, 0.255, 0.205), vec3(0.100, 0.125, 0.112), smoothstep(0.0, 0.65, height));
        return gray * (1.0 + 0.45 * pow(towardSun, 5.0));
    }

    if (onMountain)
    {
        // Thin, clear air: nearly black above and deep blue lower down, so that the white tree stands out.
        // It is paler at the horizon, and warm below the sun.
        float side = pow(0.5 + 0.5 * dot(direction, sun), 3.0);
        vec3 low = mix(vec3(0.150, 0.265, 0.430), vec3(0.420, 0.420, 0.430), side);
        vec3 glow = mix(low, vec3(0.058, 0.165, 0.360), smoothstep(0.0, 0.16, height));
        glow = mix(glow, vec3(0.018, 0.072, 0.240), smoothstep(0.10, 0.42, height));
        glow = mix(glow, vec3(0.005, 0.018, 0.100), smoothstep(0.34, 1.0, height));
        return glow + vec3(0.62, 0.60, 0.55) * pow(towardSun, 60.0) * 0.40 + vec3(1.5, 1.4, 1.2) * pow(towardSun, 320.0);
    }

    vec3 horizon = mix(vec3(0.170, 0.095, 0.165), vec3(0.78, 0.27, 0.085), pow(towardSun, 3.0));
    vec3 middle = mix(vec3(0.060, 0.048, 0.135), vec3(0.26, 0.095, 0.110), pow(towardSun, 3.0));
    vec3 color = mix(horizon, middle, smoothstep(0.0, 0.28, height));
    color = mix(color, vec3(0.012, 0.017, 0.060), smoothstep(0.15, 0.85, height));
    return color + vec3(0.85, 0.36, 0.10) * pow(towardSun, 45.0);
}

// The mist of the ugly look swallows everything a few steps away. In the jungle it is thinner.
vec3 addMist(vec3 color, float distance, vec3 direction, vec3 up, vec3 sun)
{
    float thick = 1.0 - exp(-pow(distance * (jungle ? 0.050 : 0.062), 1.5));
    return ugly || jungle ? mix(color, skyLight(direction, up, sun), thick) : color;
}

// A fixed random number from 0 to 1 for each cell, and smooth noise between them.
float randomIn(vec2 cell)
{
    cell = fract(cell * vec2(0.1031, 0.1137));
    cell += dot(cell, cell.yx + 33.33);
    return fract((cell.x + cell.y) * cell.x * 7.13);
}

float softNoise(vec2 position)
{
    vec2 cell = floor(position);
    vec2 part = fract(position);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(randomIn(cell), randomIn(cell + vec2(1.0, 0.0)), part.x),
               mix(randomIn(cell + vec2(0.0, 1.0)), randomIn(cell + vec2(1.0, 1.0)), part.x), part.y);
}

// The same in three dimensions.
float randomIn(vec3 cell)
{
    cell = fract(cell * vec3(0.1031, 0.1137, 0.0973));
    cell += dot(cell, cell.yzx + 33.33);
    return fract((cell.x + cell.y) * cell.z);
}

float softNoise(vec3 position)
{
    vec3 cell = floor(position);
    vec3 part = fract(position);
    part = part * part * (3.0 - 2.0 * part);
    vec2 e = vec2(0.0, 1.0);
    vec4 low = vec4(randomIn(cell), randomIn(cell + e.yxx), randomIn(cell + e.xyx), randomIn(cell + e.yyx));
    vec4 high = vec4(randomIn(cell + e.xxy), randomIn(cell + e.yxy), randomIn(cell + e.xyy), randomIn(cell + e.yyy));
    vec4 both = mix(low, high, part.z);
    return mix(mix(both.x, both.y, part.x), mix(both.z, both.w, part.x), part.y);
}

// The blood moon. "color" is the sky behind it.
vec3 addMoon(vec3 color, vec3 direction, vec3 up, vec3 moon)
{
    const float size = 0.105;  // radians from the middle to the rim
    vec3 side = normalize(cross(up, moon));
    vec2 place = vec2(dot(direction, side), dot(direction, cross(moon, side))) / size;
    float r = length(place);
    float edge = max(fwidth(r), 1e-3);
    if (dot(direction, moon) < 0.98)
    {
        return color;
    }

    // Dark seas, and craters with bright rims.
    float seas = 0.6 * softNoise(place * 1.7 + 11.0) + 0.3 * softNoise(place * 4.1 + 3.0) +
                 0.1 * softNoise(place * 11.0);
    float light = mix(0.30, 1.0, smoothstep(0.35, 0.62, seas));
    for (int i = 0; i < 9; ++i)
    {
        float number = float(i);
        vec2 middle = 1.5 * vec2(randomIn(vec2(number, 3.0)), randomIn(vec2(number, 8.0))) - 0.75;
        float crater = length(place - middle) / (0.05 + 0.13 * randomIn(vec2(number, 21.0)));
        light *= 1.0 - 0.35 * (1.0 - smoothstep(0.7, 0.95, crater));
        light += 0.22 * exp(-pow((crater - 1.0) / 0.13, 2.0));
    }
    light *= mix(1.0, 0.45, smoothstep(0.5, 1.0, r));
    vec3 blood = mix(vec3(0.085, 0.009, 0.006), vec3(0.50, 0.066, 0.036), light);
    return mix(color, blood, 1.0 - smoothstep(1.0 - edge, 1.0 + edge, r));
}

// Everything far away: the glow, the sun, thin clouds and, from 0 to 1, a row of dunes.
vec3 skyView(vec3 direction, vec3 up, vec3 sun, float dunes)
{
    vec3 color = skyLight(direction, up, sun);
    if (dark)
    {
        return color;
    }
    float towardSun = max(dot(direction, sun), 0.0);
    if (ugly)
    {
        color = addMoon(color, direction, up, sun);
    }
    else if (!jungle)
    {
        color += vec3(7.0, 3.9, 1.5) * smoothstep(0.99925, 0.99955, towardSun);
    }

    float height = dot(direction, up);
    if (height <= 0.0)
    {
        return color;
    }

    // Measure compass directions from the sun, so this works in any frame.
    vec3 side = normalize(cross(up, sun));
    vec2 compass = vec2(dot(direction, side), dot(direction, cross(side, up)));

    // Clouds lie in a flat layer, stretched into streaks by the wind.
    vec2 place = compass / (height + 0.10) * vec2(0.55, 1.7) + 40.0;
    if (ugly || jungle)
    {
        place += vec2(0.020, 0.006) * lookTime;
    }
    float cloud = 0.0;
    float weight = 0.5;
    for (int i = 0; i < 5; ++i)
    {
        cloud += weight * softNoise(place);
        place = mat2(1.6, 1.2, -1.2, 1.6) * place + 7.3;
        weight *= 0.5;
    }
    cloud = smoothstep(ugly ? 0.40 : 0.50, 0.78, cloud) * smoothstep(0.03, 0.16, height);
    vec3 cloudColor = mix(vec3(0.20, 0.085, 0.120), vec3(1.25, 0.46, 0.17), pow(towardSun, 5.0));
    if (ugly)
    {
        cloudColor = mix(vec3(0.0030, 0.0032, 0.0036), vec3(0.040, 0.0085, 0.0065), pow(towardSun, 16.0));
    }
    if (jungle)
    {
        cloudColor = vec3(0.070, 0.088, 0.080);
    }
    color = mix(color, cloudColor, (ugly ? 0.85 : 0.65) * cloud);

    if (dunes > 0.0)
    {
        // Two rows. The far one is paler, because more haze lies in front of it.
        vec2 around = normalize(compass) * 3.0 + 20.0;
        vec3 haze = skyLight(normalize(direction - height * up), up, sun);
        for (int row = 0; row < 2; ++row)
        {
            float shape = softNoise(around * (1.3 - 0.3 * float(row)) + 9.0 * float(row));
            float ridge = abs(2.0 * softNoise(around * 2.1 + 5.0 * float(row)) - 1.0);
            float top = (row == 0 ? 0.030 : 0.006) + 0.050 * shape + 0.012 * (1.0 - ridge);
            float soft = max(fwidth(height), 1e-4);
            vec3 hill = ugly ? vec3(0.004, 0.004, 0.005) : (jungle ? vec3(0.075, 0.105, 0.075) : vec3(0.115, 0.050, 0.050));
            vec3 dune = mix(haze, hill, (row == 0 ? 0.35 : 0.62) * smoothstep(-0.01, 0.05, height));
            color = mix(color, dune, dunes * smoothstep(-soft, soft, top - height));
        }
    }
    return color;
}

// Sunlight plus soft light from the sky. "facingSun" and "facingUp" are cosines,
// "open" is how much of the sky is unobstructed.
vec3 lightSurface(vec3 color, float facingSun, float facingUp, float lit, float open, float shine)
{
    vec3 sun = vec3(3.3, 1.65, 0.72) * lit;
    vec3 sky = mix(vec3(0.17, 0.10, 0.09), vec3(0.25, 0.22, 0.34), 0.5 + 0.5 * facingUp);
    if (ugly)
    {
        // Weak red light, so that shapes sink into the dark.
        sun = vec3(1.45, 0.20, 0.115) * lit;
        sky = mix(vec3(0.030, 0.015, 0.014), vec3(0.118, 0.066, 0.066), 0.5 + 0.5 * facingUp);
    }
    if (jungle)
    {
        // Clouds spread the light, so most of it comes from above.
        sun = vec3(0.52, 0.58, 0.44) * lit;
        sky = mix(vec3(0.13, 0.16, 0.12), vec3(0.64, 0.73, 0.65), 0.5 + 0.5 * facingUp);
    }
    if (onMoon)
    {
        // What is left of the sun is cold and blue, and the shadows are nearly black.
        sun = vec3(2.70, 3.45, 4.45) * lit;
        sky = mix(vec3(0.024, 0.028, 0.035), vec3(0.036, 0.050, 0.072), 0.5 + 0.5 * facingUp);
    }
    if (onMountain)
    {
        // A white sun, and blue shadows.
        sun = vec3(2.75, 2.50, 2.12) * lit;
        sky = mix(vec3(0.255, 0.290, 0.350), vec3(0.215, 0.330, 0.560), 0.5 + 0.5 * facingUp);
    }
    if (lab)
    {
        // White lamps above, and white walls all around.
        sun = vec3(1.25, 1.29, 1.33) * lit;
        sky = mix(vec3(0.42, 0.43, 0.44), vec3(0.68, 0.70, 0.72), 0.5 + 0.5 * facingUp);
    }
    if (dark)
    {
        // Just enough to find your way.
        sun = vec3(0.030, 0.032, 0.035) * lit;
        sky = vec3(0.012, 0.013, 0.014);
    }
    return color * (sun * max(facingSun, 0.0) + sky * open) + sun * shine;
}

// How much of a pixel is covered by lines "spacing" apart. "width" is the pixel's
// size on the floor, separately for each direction.
vec2 lineCoverage(vec2 position, float spacing, vec2 width)
{
    vec2 toLine = abs(position - spacing * round(position / spacing));
    return clamp(1.0 - toLine / width, 0.0, 1.0);
}
