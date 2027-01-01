// Joined after cinema_light.glsl. The kinds must match cinema.cpp.

uniform float seatGlow;
uniform float handleLight;  // of the small lamp on the handle

in vec3 worldPosition;
in vec3 worldNormal;
in vec3 local;
in vec3 localNormal;
flat in float kind;
flat in vec3 handle;

out vec4 outColor;

// The screen in something smooth, all blurred.
vec3 mirrored(vec3 direction, vec3 normal)
{
    vec3 bounced = reflect(direction, normal);
    float way = bounced.z < -0.05 ? (photoMiddle.z - worldPosition.z) / bounced.z : 0.0;
    return way > 0.0 ? pictureAt((worldPosition + way * bounced).xy - photoMiddle.xy, 7.0) : vec3(0.0);
}

// A seam: how deep it is, from 0 to 1, and which way its sides lean.
vec2 seamAt(float away, float width)
{
    float way = away / width;
    float deep = exp(-way * way);
    return vec2(deep, 2.0 * way * deep);
}

void main()
{
    vec3 direction = normalize(worldPosition - eye);
    vec3 normal = normalize(worldNormal);
    vec3 facing = normalize(localNormal);

    // The row in front takes the light away from below, and the cushions from each other.
    float open = mix(0.10, 1.0, smoothstep(0.10, 0.95, local.y));
    vec3 color;

    // Nothing here is perfectly smooth. Grain and small dents only show up close.
    float covers = max(fwidth(local.x), max(fwidth(local.y), fwidth(local.z)));
    float grit = 0.0;
    vec3 dents = vec3(0.0);
    if (covers < 0.05)
    {
        grit = (softNoise(worldPosition * 47.0) + 0.7 * softNoise(worldPosition * 109.0) - 0.85) * (1.0 - smoothstep(0.006, 0.022, covers));
        dents = vec3(softNoise(worldPosition * 19.0), softNoise(worldPosition * 19.0 + 17.0), softNoise(worldPosition * 19.0 + 43.0)) - 0.5;
        dents *= 1.0 - smoothstep(0.012, 0.05, covers);
    }
    if (kind < 0.5)
    {
        bool back = local.y > 0.56;
        float corner = smoothstep(0.0, 0.17, length(vec2(local.y - 0.53, local.z - 0.16)));
        open *= mix(0.30, 1.0, corner) * mix(0.55, 1.0, smoothstep(0.345, 0.29, abs(local.x)) + (back ? smoothstep(0.66, 0.80, local.y) : 0.0));

        // Padded in wide upright channels, with a cushion for the head above them.
        float inFront = back ? smoothstep(0.1, 0.6, -facing.z) : smoothstep(0.3, 0.8, facing.y);
        float head = back ? smoothstep(1.005, 1.000, local.y) : 1.0;
        float near = 1.0 - smoothstep(0.012, 0.045, fwidth(local.x) + fwidth(local.y));
        float across = local.x / 0.112 + 0.5;
        vec2 channel = seamAt((fract(across) - 0.5) * 0.112 - 0.056 * sign(fract(across) - 0.5), 0.011) * (abs(local.x) < 0.25 ? 1.0 : 0.0);
        vec2 neck = back ? seamAt(local.y - 1.005, 0.012) : vec2(0.0);
        channel *= inFront * head * near;
        neck *= inFront * near;

        // Every channel is round, and so is the cushion for the head.
        float round = abs(local.x) < 0.28 ? 2.0 * (fract(across) - 0.5) : 0.0;
        round *= inFront * head * (1.0 - smoothstep(0.03, 0.09, fwidth(local.x)));
        normal = normalize(normal + vec3(0.42 * round * abs(round) + 0.20 * channel.y, 0.0, 0.0) + vec3(0.0, 0.35 * neck.y, 0.0));
        normal = normalize(normal + 0.07 * dents);
        float seams = (1.0 - 0.55 * max(channel.x, neck.x)) * (1.0 - 0.30 * pow(abs(round), 4.0));

        // The velvet: brushed this way and that, with a fine nap when we are close.
        float brushed = softNoise(worldPosition * 5.0 + 1.3 * softNoise(worldPosition * 11.0));
        float seen = 1.0 - smoothstep(0.001, 0.006, fwidth(local.x) + fwidth(local.y));
        float nap = seen > 0.0 ? mix(1.0, 0.84 + 0.20 * softNoise(mat3(0.80, 0.36, -0.48, -0.60, 0.48, -0.64, 0.0, 0.80, 0.60) * local * 260.0) + 0.12 * softNoise(mat3(0.36, -0.80, 0.48, 0.48, 0.60, 0.64, -0.80, 0.0, 0.60) * local * 610.0), seen) : 1.0;
        vec3 light = screenLight(worldPosition, normal, 0.40) * open * seams;
        float sheen = pow(1.0 - clamp(abs(dot(normal, direction)), 0.0, 1.0), 2.2);
        vec3 cloth = vec3(0.074, 0.0078, 0.0090) * (0.93 + 0.14 * brushed) * nap * (1.0 + 0.25 * grit);
        color = light * (cloth + (cloth + 0.005) * (1.1 + 0.3 * brushed) * sheen);
    }
    else if (kind < 1.5)
    {
        vec3 light = screenLight(worldPosition, normal, 0.2) * open;
        color = vec3(0.019, 0.017, 0.016) * (1.0 + 0.30 * grit) * light + 0.008 * open * mirrored(direction, normal);
    }
    else if (kind < 2.5 || kind > 4.5)
    {
        normal = normalize(normal + 0.03 * dents);
        vec3 shiny = (kind < 2.5 ? vec3(0.46, 0.295, 0.130) : vec3(0.60, 0.235, 0.115)) * (1.0 + 0.10 * grit);  // brass or copper
        color = shiny * (0.22 * screenLight(worldPosition, normal, 0.3) + 0.40 * mirrored(direction, normal));
        vec3 away = local - vec3(0.375, 0.705, -0.14);
        color += shiny * lampColor * (0.10 + 0.5 * seatGlow) * exp(-22.0 * length(away));
        if (kind > 4.5)
        {
            // Brushed copper: nearly black, or bright where it mirrors something. That is the glow of
            // the hall at eye height, and below it the red carpet.
            float fine = 1.0 - smoothstep(0.0008, 0.004, covers);
            float lines = (softNoise(vec2(local.y * 620.0, 9.0 * (local.x + local.z))) + 0.6 * softNoise(vec2(local.y * 1500.0, 14.0 * (local.x + local.z))) - 0.8) * fine;
            vec3 bounced = reflect(direction, normalize(normal + vec3(0.0, 0.018 * lines, 0.0)));
            float hall = exp(-pow((bounced.y - 0.34) / 0.30, 2.0)) + 0.35 * smoothstep(0.55, 0.95, bounced.y);
            float carpet = smoothstep(-0.05, -0.6, bounced.y);
            vec3 around = vec3(1.0, 0.88, 0.76) * (0.06 + 0.66 * hall) + vec3(0.26, 0.10, 0.07) * carpet;
            float edge = pow(1.0 - clamp(abs(dot(normal, direction)), 0.0, 1.0), 4.0);
            vec3 copper = mix(vec3(0.56, 0.235, 0.125), vec3(0.95, 0.70, 0.55), 0.6 * edge);
            color = 0.45 * color + copper * around * (0.06 + 0.34 * brightness) * (1.0 + 0.14 * lines);
        }
    }
    else if (kind < 3.5)
    {
        color = lampColor * (0.55 + 2.2 * seatGlow);
    }
    else
    {
        // Dark polished wood. The grain runs along the handles, and up the back.
        vec3 stretched = abs(local.x) > 0.33 ? local * vec3(90.0, 90.0, 7.0) : local * vec3(60.0, 5.0, 60.0);
        float grain = softNoise(stretched + 2.0 * softNoise(stretched * 0.3) + worldPosition.x);
        grain = mix(0.5, grain, 1.0 - smoothstep(0.004, 0.02, fwidth(local.x) + fwidth(local.y)));
        vec3 wood = mix(vec3(0.030, 0.011, 0.006), vec3(0.085, 0.034, 0.015), grain);
        wood *= 1.0 + 0.15 * grit;
        float mirror = (0.04 + 0.5 * pow(1.0 - clamp(abs(dot(normal, direction)), 0.0, 1.0), 5.0));
        color = open * (wood * screenLight(worldPosition, normal, 0.2) + mirror * (mirrored(direction, normal) + 0.25 * spotLight(worldPosition, normal, 0.2)));
    }
    if (kind != 2.0 && kind != 3.0 && kind != 5.0)
    {
        float toHandle = length(local - handle);
        color += (kind < 0.5 ? vec3(1.3, 0.035, 0.06) : vec3(0.20, 0.12, 0.07)) * lampColor * handleLight * 0.17 * exp(-8.0 * toHandle);
    }
    outColor = vec4(finish(color, worldPosition), 1.0);
}
