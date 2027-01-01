// The sea of clouds, in a smaller picture that mountain_sky.frag then shows. Joined
// after look.glsl, moon_noise.glsl, mountain_air.glsl and mountain_ray.glsl.

in vec2 screen;

uniform vec2 halfView;
uniform mat3 worldFromView;
uniform vec3 sunPlace;  // towards the sun
uniform float pixelAngle;

out vec4 outColor;

// How uneven the top of the fog is, in units, and how that changes along x, y and z.
vec4 puffs(vec3 there)
{
    there.xz += cloudDrift();
    return (steepNoise(there / vec3(13.0, 7.0, 13.0)) - vec4(0.5, 0.0, 0.0, 0.0)) * vec4(3.4, 3.4 / vec3(13.0, 7.0, 13.0)) +
           (steepNoise(there / vec3(5.0, 3.4, 5.0) + 5.0) - vec4(0.5, 0.0, 0.0, 0.0)) * vec4(1.1, 1.1 / vec3(5.0, 3.4, 5.0));
}

void main()
{
    vec3 direction = normalize(worldFromView * vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    vec3 toSun = sunPlace;
    vec3 inView = normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    Ray ray = rayAlong(inView, direction);
    vec3 level = aboveHorizon(direction);
    if (level.y > 0.02)
    {
        outColor = vec4(skyLight(level, vec3(0.0, 1.0, 0.0), aboveHorizon(toSun)), 1.0);
        return;
    }
    flattenClouds(curveRadius > 0.0 ? 5.66 / curveRadius : 0.0);
    float start = wayDownTo(cloudTop, ray);
    float ahead = max(dot(direction, toSun), 0.0);
    float jitter = fract(52.9829 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.00584))));

    // Light that goes on almost straight makes the edges glow around the sun.
    vec3 sunlight = vec3(0.50, 0.49, 0.46) * (0.85 + 0.9 * pow(ahead, 8.0));

    // Take big steps through clear air, and small ones inside the clouds.
    const float margin = 2.4;
    float way = 0.0;
    float clear = 1.0;  // how much still comes through
    float reached = 0.0;
    vec3 color = vec3(0.0);
    for (int i = 0; i < 48 && clear > 0.06; ++i)
    {
        float away = start + way;
        float detail = max(1.2 * pixelAngle * away, 0.3);
        float falling;
        vec3 there = placeOn(ray, away, falling);
        float top = cloudAt(there.xz, detail);
        float above = there.y - top;
        float least = max(0.60, 0.0085 * away);
        if (above > margin)
        {
            way += max((above - 0.6 * margin) * 0.62 / (0.75 - 0.5 * falling), least) * (i == 0 ? 0.5 + 0.5 * jitter : 1.0);
            continue;
        }
        vec4 puff = puffs(there);
        float bumps = puff.x;
        float thick = clamp((bumps - above) / 6.5, 0.0, 1.0);
        float stride = least * (1.0 + 0.12 * float(i) * step(0.01, thick));
        if (thick > 0.0)
        {
            // How much cloud lies between here and the sun: small puffs close by, big heads farther away.
            float shade = 0.55 * max(dot(puff.yzw, toSun) + 0.30, 0.0) + 0.07 * max(-above, 0.0);
            for (float far = 5.0; far < 40.0; far *= 4.5)
            {
                vec3 next = there + far * toSun;
                shade += 1.25 * clamp((cloudAt(next.xz, max(detail, 0.15 * far)) - next.y) / (1.0 + 0.16 * far), 0.0, 1.0);
            }
            float lit = 0.80 * exp(-2.0 * shade) + 0.20 * exp(-0.5 * shade);
            float high = clamp(1.0 + (there.y - cloudTop) / cloudDepth, 0.0, 1.0);
            float open = exp(-0.12 * max(-above, 0.0)) * (0.35 + 0.65 * high);
            vec3 sky = mix(vec3(0.100, 0.165, 0.275), vec3(0.235, 0.325, 0.445), open);
            float hides = 1.0 - exp(-1.00 * thick * stride / max(0.45 * least, 0.45));
            color += clear * hides * (sky + sunlight * lit);
            reached += clear * hides * away;
            clear *= 1.0 - hides;
        }
        way += stride * (reached > 0.0 ? 1.0 : 0.6 + 0.4 * jitter);
        if (there.y < cloudTop - cloudDepth - margin)
        {
            break;
        }
    }
    float seen = max(1.0 - clear, 1e-3);
    float away = clear > 0.95 ? start + way : reached / seen;
    if (clear > 0.06)
    {
        // Too far to go there in such small steps.
        float falling;
        vec3 there = placeOn(ray, start + way, falling);
        color += clear * cloudColor(there, max(1.4 * pixelAngle * (start + way), 1.0), direction, toSun);
    }
    outColor = vec4(addAir(color, hazeAt(away), level, aboveHorizon(toSun)), 1.0);
}
