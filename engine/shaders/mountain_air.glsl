// The sea of fog around the mountain, and the air in front of everything. Joined after look.glsl.

uniform sampler2D cloudMap;  // see makeCloudMap()

const float cloudTop = -7.5;     // no cloud is higher
float cloudDepth = 15.0;  // less where space is curved, see flattenClouds()

void flattenClouds(float curved)
{
    cloudDepth = mix(15.0, 8.0, clamp(curved, 0.0, 1.0));
}

// All of the fog moves together, and so slowly that one hardly notices. In units along x and z.
vec2 cloudDrift()
{
    return lookTime * vec2(0.085, 0.033);
}

// The height of the clouds. What is smaller than "detail" is left out.
float cloudAt(vec2 place, float detail)
{
    detail = max(detail, 3.5);  // fog has no sharp edges
    place += cloudDrift();
    float big = textureLod(cloudMap, place / 620.0, log2(detail / 620.0 * 1024.0)).r;
    vec2 turned = vec2(0.8 * place.x + 0.6 * place.y, 0.8 * place.y - 0.6 * place.x);
    float small = textureLod(cloudMap, turned / 171.0, log2(detail / 171.0 * 1024.0)).r;
    float low = clamp(1.30 - 1.02 * big - 0.42 * small, 0.0, 1.0);
    return cloudTop - cloudDepth * (low - 0.5 * low * low * low);  // no gaps that go on forever
}

// The colour of the clouds at a place on them. "direction" goes from us to there.
vec3 cloudColor(vec3 place, float detail, vec3 direction, vec3 toSun)
{
    float e = max(1.3 * detail, 0.9);
    float here = cloudAt(place.xz, detail);
    vec2 slope = vec2(cloudAt(place.xz + vec2(e, 0.0), detail), cloudAt(place.xz + vec2(0.0, e), detail)) - here;
    vec3 normal = normalize(vec3(-slope.x, e, -slope.y));
    float high = clamp(1.0 + (here - cloudTop) / cloudDepth, 0.0, 1.0);

    // Clouds throw shadows on each other.
    vec2 way = normalize(toSun.xz);
    float rise = toSun.y / length(toSun.xz);
    float hidden = 0.0;
    for (float away = 5.0; away < 90.0; away *= 2.3)
    {
        hidden = max(hidden, (cloudAt(place.xz + away * way, max(detail, 0.25 * away)) - here - rise * away) / (1.5 + 0.10 * away));
    }
    float lit = 1.0 - smoothstep(0.0, 1.0, hidden);
    float facing = clamp(0.30 + 0.95 * dot(normal, toSun), 0.0, 1.0);
    float ahead = max(dot(direction, toSun), 0.0);

    vec3 shade = mix(vec3(0.120, 0.200, 0.370), vec3(0.235, 0.325, 0.445), smoothstep(0.25, 0.9, high) * (0.55 + 0.45 * normal.y));
    vec3 light = mix(vec3(0.48, 0.47, 0.45), vec3(0.58, 0.56, 0.50), pow(ahead, 3.0));
    vec3 color = shade + light * lit * facing * (0.55 + 0.45 * high);
    return color + vec3(0.4, 0.38, 0.33) * pow(ahead, 10.0) * lit * high * 0.55;  // light comes through from behind
}

// What the air does to something "away" units from us.
vec3 addAir(vec3 color, float away, vec3 direction, vec3 toSun)
{
    vec3 flat2 = normalize(vec3(direction.x, max(direction.y, 0.015), direction.z));
    float thick = 1.0 - exp(-pow(away / 1500.0, 1.25));
    return mix(color, skyLight(flat2, vec3(0.0, 1.0, 0.0), toSun), thick);
}

// Clouds lie against the slopes. "soft" is how far up they reach.
vec3 addClouds(vec3 color, vec3 place, float soft, float detail, vec3 direction, vec3 toSun)
{
    float above = place.y - cloudTop;
    if (above > soft)
    {
        return color;
    }
    float wisps = soft * (0.15 + 0.85 * textureLod(cloudMap, (place.xz + vec2(place.y) + cloudDrift()) / (9.0 * soft), 1.0).r);
    return mix(color, cloudColor(place, max(detail, 2.0), direction, toSun), 1.0 - smoothstep(0.0, wisps, above));
}
