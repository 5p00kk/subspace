// Joined after cinema_surfaces.glsl.

uniform int part;
uniform sampler2D caption;  // only its red counts

in vec3 worldPosition;
in vec2 cloth;
in float squeeze;

out vec4 outColor;

// Cloth up close: crossing threads, none as thick as the next. Around 1.
float threadsAt(vec2 place, float covers)
{
    float seen = 1.0 - smoothstep(0.0012, 0.005, covers);
    vec2 thread = place * 950.0 + 3.0 * vec2(softNoise(place * vec2(60.0, 9.0)), softNoise(place * vec2(9.0, 60.0)));
    return 1.0 + seen * 0.22 * (sin(thread.x) * 0.6 + sin(thread.y) * 0.4);
}

vec3 curtainColor(vec3 p, vec3 direction)
{
    float covers = max(fwidth(cloth.x), fwidth(cloth.y));
    float fine = 1.0 - smoothstep(0.10, 0.45, fwidth(cloth.x));
    float pleat = mix(0.55, drapeAt(cloth).x, fine);

    // Heavy velvet is never perfectly smooth.
    const float e = 0.012;
    const vec2 crushed = vec2(5.5, 1.5);
    float here = roughAt(cloth * crushed, 5.5 * covers);
    float aside = (roughAt((cloth + vec2(e, 0.0)) * crushed, 5.5 * covers) - here) / e;
    float above = (roughAt((cloth + vec2(0.0, e)) * crushed, 5.5 * covers) - here) / e;
    vec3 normal = normalize(mix(vec3(0.0, 0.0, 1.0), drapeNormal(cloth, squeeze), fine));
    normal = normalize(normal - 0.025 * vec3(aside, above, 0.0));
    float front = max(normal.z, 0.0);
    normal.z = -normal.z;  // it faces the screen
    normal = normalize(normal + vec3(-2.0 * p.x / bend, 0.0, 0.0));
    vec3 light = screenLight(p, normal) * (1.0 - 0.9 * smoothstep(6.0, 30.0, cloth.y));

    // Its pile lies this way and that, and every thread takes the light differently.
    float nap = roughAt(cloth * vec2(70.0, 24.0), 70.0 * covers);
    vec3 color = vec3(0.135, 0.0095, 0.0110) * max(1.0 + 0.20 * here + 0.8 * nap, 0.15) * threadsAt(cloth, covers);

    float near = 1.0 - smoothstep(0.004, 0.03, covers);
    float seam = exp(-pow((cloth.y - 0.20 - 0.02 * here) / 0.010, 2.0)) + (cloth.y < 7.0 ? exp(-pow((abs(cloth.x) - 0.15) / 0.008, 2.0)) : 0.0);
    light *= (0.35 + 0.65 * front) * mix(0.55, 1.0, smoothstep(0.0, 1.2, cloth.y)) * mix(1.0, squeeze, 0.5) * (1.0 - 0.5 * near * min(seam, 1.0));
    return clothLight(color, light, 1.0, pleat, dot(normal, direction));
}

// The display of the device on our seat: glowing letters behind dark glass.
vec3 displayColor(vec2 place, vec2 covers, vec3 direction)
{
    vec2 way = 0.5 + 0.5 * place / captionHalf;
    float level = log2(max(max(covers.x, covers.y), 1e-4));
    float text = textureLod(caption, way, max(level - 0.6, 0.0)).r;
    float halo = textureLod(caption, way, max(level, 4.0)).r;
    vec2 corner = max(abs(place) - captionHalf + 0.016, 0.0);
    float lit = 1.0 - smoothstep(0.009, 0.012, length(corner));  // a black rim with round corners
    vec3 color = lit * brightness * (vec3(0.0105, 0.0090, 0.0085) + vec3(1.0, 0.80, 0.56) * (0.80 * text + 0.035 * halo));

    // The glass shines where we look along it.
    float along = 1.0 - clamp(abs(dot(direction, normalize(cross(captionRight, captionUp)))), 0.0, 1.0);
    return color + (0.003 + 0.06 * pow(along, 5.0)) * wholePicture();
}

void main()
{
    vec3 direction = normalize(worldPosition - eye);
    vec2 onScreen = worldPosition.xy - photoMiddle.xy;
    vec2 limit = abs(onScreen) - pictureHalf();

    // How much of the picture one pixel covers. This must not be inside of a condition.
    vec2 size = vec2(textureSize(picture, 0));
    vec2 along = fwidth(onScreen) / (2.0 * pictureHalf()) * size;
    float level = max(log2(max(along.x, along.y)) - 0.5, 0.0);
    if (part == 1 && max(limit.x, limit.y) < 0.0)
    {
        // Exactly the colours that the photo has.
        outColor = vec4(fade * pow(pictureAt(onScreen, level), vec3(1.0 / 2.2)), 1.0);
        return;
    }
    vec2 covers = fwidth(cloth) / (2.0 * captionHalf) * vec2(textureSize(caption, 0));
    if (part == 4)
    {
        outColor = vec4(finish(displayColor(cloth, covers, direction), worldPosition), 1.0);
        return;
    }
    vec3 color = part == 0 ? floorColor(worldPosition) : part == 1 ? wallColor(worldPosition) : curtainColor(worldPosition, direction);
    outColor = vec4(finish(color, worldPosition), 1.0);
}
