// The snow, the court and the mandala. Joined after mountain_snow.glsl.

// Painted once, see mandala.frag and court.frag. Of the heights only the slopes are kept.
uniform sampler2D mandalaColors;
uniform sampler2D mandalaSlopes;
uniform sampler2D courtColors;
uniform sampler2D courtSlopes;

out vec4 outColor;

void main()
{
    if (local.y < cloudTop)
    {
        discard;  // the clouds hide it
    }
    Sight sight = sightOf();
    vec3 toSun = sight.toSun;
    vec3 direction = sight.direction;
    float away = sight.away;
    vec3 facing = normalize(localNormal);
    vec2 place = local.xz;
    float pixel = max(length(dFdx(place)), length(dFdy(place)));
    float r = length(place);

    float sky = open;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        float distance = length(place - treePlace[tree].xz) / treePlace[tree].w;
        sky *= mix(1.0, openBeside(distance), treeShown[tree]);
    }
    float lit = sunlightOnFloor(place, dFdx(place), dFdy(place));
    lit *= moonShadow(sight.point, turnIntoSpace(sight.point, facing));

    float cover = 1.0;  // how much snow lies here
    vec3 stone = vec3(0.0);
    vec3 stoneNormal = vec3(0.0, 1.0, 0.0);
    float gloss = 0.0;
    if (r < mandalaRadius)
    {
        cover = 0.0;
        vec2 there = place / (2.0 * mandalaReach) + 0.5;
        vec3 painted = texture(mandalaColors, there).rgb;
        vec2 slope = texture(mandalaSlopes, there).rg;
        stone = painted * painted;
        float seen = 1.0 - smoothstep(0.0015, 0.006, pixel);
        if (seen > 0.0)
        {
            // Single grains of powder.
            vec2 grain = floor(place * 430.0);
            stone *= mix(1.0, 0.62 + 0.76 * randomIn(grain), seen);
            slope += seen * 0.50 * (vec2(randomIn(grain + 31.0), randomIn(grain + 57.0)) - 0.5);
        }
        if (r < 0.78)
        {
            stone = mix(vec3(0.030, 0.020, 0.014), vec3(0.085, 0.055, 0.036), quickNoise(place * 17.0));  // earth for the tree
        }
        stoneNormal = normalize(vec3(-1.4 * slope.x, 1.0, -1.4 * slope.y));
    }
    else if (r < courtRadius + 1.0)
    {
        vec2 there = place / (2.0 * courtReach) + 0.5;
        vec4 painted = texture(courtColors, there);
        cover = smoothstep(0.66, 0.73, painted.a);
        if (cover < 1.0)
        {
            stone = painted.rgb * painted.rgb;
            vec2 slope = 0.60 * texture(courtSlopes, there).rg;
            float seen = 1.0 - smoothstep(0.003, 0.009, pixel);
            if (seen > 0.0)
            {
                // What is too small for the picture: crystals, and how rough they are.
                vec3 fine = steepNoise(place * 120.0 + 31.0);
                stone *= mix(1.0, 0.62 + 0.38 * smoothstep(0.22, 0.36, fine.x) + 0.45 * smoothstep(0.66, 0.80, fine.x), seen);
                slope += 0.10 * seen * fine.yz;
            }
            stoneNormal = normalize(vec3(-1.4 * slope.x, 1.0, -1.4 * slope.y));
            gloss = 0.30;
        }
    }

    vec3 color = vec3(0.0);
    vec3 up = vec3(0.0, 1.0, 0.0);
    if (cover < 0.995)
    {
        float facingSun = dot(stoneNormal, toSun);
        color = lightSurface(stone, facingSun, stoneNormal.y, lit, sky, 0.0);
        if (gloss > 0.0)
        {
            vec3 mirrored = reflect(direction, stoneNormal);
            mirrored.y = abs(mirrored.y);
            float grazing = pow(1.0 - max(dot(stoneNormal, -direction), 0.0), 5.0);
            color += gloss * (0.02 + 0.35 * grazing) * sky * skyLight(mirrored, up, toSun);
        }
    }
    if (cover > 0.0)
    {
        vec2 slope = snowSlope(place, pixel) * mix(0.35, 1.0, smoothstep(courtRadius - 1.0, courtRadius + 2.0, r));
        vec3 normal = normalize(facing + vec3(-slope.x, 0.0, -slope.y));
        vec3 snow = snowLight(normal, toSun, -direction, lit, sky, place, pixel);
        float bare = smoothstep(0.80, 0.62, facing.y + 0.22 * (quickNoise(local * 0.9) - 0.5) + 0.12 * (quickNoise(local * 4.0) - 0.5));
        if (bare > 0.0)
        {
            vec3 rough = facing;
            vec3 rock = rockAt(local, rough, pixel);
            snow = mix(snow, lightSurface(rock, dot(rough, toSun), rough.y, lit, sky, 0.0), bare);
        }
        color = mix(color, snow, cover);
    }
    color = drawGrid(color, place, fwidth(place));
    color = addClouds(color, local, 7.0, pixel, direction, toSun);
    outColor = vec4(toScreen(addAir(color, away, direction, toSun)), 1.0);
}
