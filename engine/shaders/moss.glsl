// The ground of the jungle look: wet moss with flat stones in it. Joined after sand.glsl.

float mossNoise(vec2 position)
{
    return 0.55 * softNoise(position) + 0.30 * softNoise(position * 2.3 + 7.0) + 0.15 * softNoise(position * 5.1 + 3.0);
}

// See moss_picture.frag for what is in these. They must be as large as in ground_textures.cpp.
uniform sampler2D mossColors;
uniform sampler2D mossSlopes;
uniform sampler2D stoneColors;
uniform sampler2D stoneSlopes;
const float mossTile = 3.0;  // units
const float stoneTile = 2.4;

// What a picture adds to the plain colour, and its height from 0 to 1.
vec4 detailAt(sampler2D picture, vec2 place, vec2 across, vec2 down)
{
    vec4 seen = textureGrad(picture, place, across, down);
    return vec4(3.0 * seen.rgb * seen.rgb, seen.a);
}

// Soft hills under the moss.
float mossLumps(vec2 position)
{
    return 0.22 * softNoise(position * 1.3) + 0.085 * softNoise(position * 3.7 + 5.0) + 0.015;
}

// From dark green to a light, grayish green. "grit" is fine noise from 0 to 1.
vec3 mossColor(vec2 position, float grit)
{
    vec3 color = mix(vec3(0.024, 0.041, 0.018), vec3(0.078, 0.108, 0.042), smoothstep(0.30, 0.70, mossNoise(position * 0.9)));
    color = mix(color, vec3(0.170, 0.195, 0.145), 0.75 * smoothstep(0.52, 0.75, mossNoise(position * 0.37 + 19.0)));
    return color * (0.45 + 1.1 * grit);
}

vec3 stoneColor(vec2 position, float grit)
{
    vec3 color = mix(vec3(0.075, 0.081, 0.078), vec3(0.200, 0.208, 0.196), mossNoise(position * 1.9 + 31.0));
    return color * (0.65 + 0.7 * grit);
}

// The finished colour. See ashAt() for what the arguments mean, and Sand for "across" and "down".
vec3 mossAt(vec2 position, vec2 across, vec2 down, vec3 ground, vec3 sun, float lit, float open)
{
    breakLight = jungle ? breakAt(vec3(position.x, ground.x, position.y)) : breakLight;
    float size = max(length(across), length(down));
    float detail = 1.0 - smoothstep(0.04, 0.40, size);  // too small to see far away
    const float e = 0.02;
    float here = mossLumps(position);
    vec2 slope = vec2(mossLumps(position + vec2(e, 0.0)), mossLumps(position + vec2(0.0, e))) - here;
    slope *= detail / e;

    // The same picture twice, once turned and larger, so that nobody sees it repeat.
    const mat2 turn = mat2(0.57, 0.62, -0.62, 0.57);
    float second = smoothstep(0.38, 0.62, softNoise(position * 0.8 + 90.0));
    vec4 moss = vec4(0.0);
    vec2 mossSlope = vec2(0.0);
    if (second < 1.0)
    {
        moss += (1.0 - second) * detailAt(mossColors, position / mossTile, across / mossTile, down / mossTile);
        mossSlope += (1.0 - second) * textureGrad(mossSlopes, position / mossTile, across / mossTile, down / mossTile).rg;
    }
    if (second > 0.0)
    {
        vec2 place = turn * position / mossTile;
        moss += second * detailAt(mossColors, place, turn * across / mossTile, turn * down / mossTile);
        mossSlope += second * (textureGrad(mossSlopes, place, turn * across / mossTile, turn * down / mossTile).rg * turn);
    }

    // Stones lie where this is high. Moss grows over their edges, tuft by tuft.
    float bare = mossNoise(position * 0.55 + 50.0) - 0.06 * (moss.a - 0.5);
    float stone = smoothstep(0.645, 0.662 + 0.04 * min(size, 1.0), bare);
    vec3 color = mossColor(position, 0.5) * moss.rgb;
    color *= 1.0 - 0.45 * detail * smoothstep(0.615, 0.650, bare);  // little light gets to the moss beside them
    if (stone > 0.0)
    {
        vec4 rock = detailAt(stoneColors, position / stoneTile, across / stoneTile, down / stoneTile);
        vec2 rockSlope = textureGrad(stoneSlopes, position / stoneTile, across / stoneTile, down / stoneTile).rg;
        vec3 rockColor = stoneColor(position, 0.5) * rock.rgb * (1.0 - 0.5 * detail * (1.0 - smoothstep(0.655, 0.700, bare)));
        color = mix(color, rockColor, stone);
        mossSlope = mix(mossSlope, rockSlope, stone);
    }
    slope = mix(1.0, 0.25, stone) * slope + 0.9 * mossSlope;
    vec3 normal = normalize(vec3(-ground.y - slope.x, 1.0, -ground.z - slope.y));
    color *= 0.60 + 0.40 * smoothstep(0.07, 0.25, here);  // dark and wet in the dips
    if (!jungle)
    {
        return lightSurface(color, dot(normal, sun), normal.y, lit, open, 0.0);
    }

    // Rain water stands in the dips of the stones, and everything else is wet.
    float pool = stone * smoothstep(0.172, 0.150, here + 0.03 * (softNoise(position * 2.1) - 0.5));
    vec3 smoothed = normalize(mix(normal, vec3(-ground.y, 1.0, -ground.z), 0.97 * pool));
    color *= mix(1.0, 0.30, pool) * mix(1.0, 0.72, stone);
    vec3 toEye = normalize(breakEye - vec3(position.x, ground.x, position.y));
    vec3 mirrored = reflect(-toEye, smoothed);
    mirrored.y = abs(mirrored.y);
    float grazing = pow(1.0 - clamp(dot(toEye, smoothed), 0.0, 1.0), 5.0);
    float wet = mix(mix(0.10, 0.45, stone), 1.0, pool) * detail;
    vec3 light = lightSurface(color, dot(smoothed, sun), smoothed.y, lit, open, 0.0);
    vec3 around = 1.5 * skyLight(mirrored, vec3(0.0, 1.0, 0.0), sun);
    if (pool > 0.01)
    {
        around = mix(around, 1.7 * rainClouds(around / 1.5, mirrored, vec3(0.0, 1.0, 0.0), sun), pool);
    }
    light += wet * (mix(0.03, 0.14, pool) + 0.80 * grazing) * open * around;
    float glint = pow(max(dot(mirrored, sun), 0.0), mix(26.0, 420.0, pool)) * mix(0.10, 2.5, pool);
    return light + breakColor * breakLight * lit * wet * glint;
}
