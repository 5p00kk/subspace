// The morning sky above the mountain, and below it the clouds that were drawn before. Crystals of ice in
// the air make a halo around the sun. Joined after look.glsl, mountain_air.glsl and mountain_ray.glsl.

in vec2 screen;

uniform vec2 halfView;
uniform mat3 worldFromView;
uniform vec3 sunPlace;  // towards the sun
uniform sampler2D cloudPicture;

out vec4 outColor;

// The colours of a ring of light, from red on its inside to blue. "x" is 0 in its middle.
vec3 rainbow(float x)
{
    vec3 apart = (vec3(x) - vec3(-0.75, 0.05, 0.85)) / vec3(0.55, 0.62, 0.95);
    return exp(-apart * apart) * vec3(1.0, 0.86, 0.95);
}

void main()
{
    vec3 direction = normalize(worldFromView * vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    vec3 level = aboveHorizon(direction);
    if (level.y < 0.0)
    {
        // Four soft samples hide the pixels of the smaller picture.
        vec2 e = 0.80 / vec2(textureSize(cloudPicture, 0));
        vec3 clouds = texture(cloudPicture, screen + vec2(e.x, 0.4 * e.y)).rgb + texture(cloudPicture, screen - vec2(e.x, 0.4 * e.y)).rgb +
                      texture(cloudPicture, screen + vec2(-0.4 * e.x, e.y)).rgb + texture(cloudPicture, screen + vec2(0.4 * e.x, -e.y)).rgb;
        outColor = vec4(toScreen(0.25 * clouds), 1.0);
        return;
    }
    float towardSun = max(dot(direction, sunPlace), 0.0);
    vec3 color = skyLight(level, vec3(0.0, 1.0, 0.0), aboveHorizon(sunPlace));
    float height = level.y;

    // Thin clouds of ice, drawn out by the wind.
    vec2 place = level.xz / (height + 0.12);
    vec2 along = vec2(0.80 * place.x + 0.60 * place.y, 0.80 * place.y - 0.60 * place.x);
    vec2 drift = vec2(0.0006, 0.0) * lookTime;
    float bend = textureLod(cloudMap, along * 0.030, 2.0).r - 0.5;
    float veil = 0.58 * texture(cloudMap, along * vec2(0.045, 0.21) + drift + 0.12 * bend).r +
                 0.42 * texture(cloudMap, along * vec2(0.13, 0.80) + 2.0 * drift + 0.3 + 0.20 * bend).r;
    veil = smoothstep(0.50, 0.86, veil) * smoothstep(0.03, 0.25, height);
    color = mix(color, vec3(0.34, 0.43, 0.56) * (0.72 + 0.9 * pow(towardSun, 10.0)), 0.42 * veil);

    // The halo is 22 degrees away from the sun, and brightest on both sides of it. A wider one is faint.
    float angle = acos(clamp(dot(direction, sunPlace), -1.0, 1.0));
    float beside = exp(-pow((direction.y - sunPlace.y) / 0.045, 2.0));
    float shown = (0.75 + 0.5 * veil) * smoothstep(0.0, 0.10, height);
    color *= 1.0 - 0.10 * shown * (1.0 - smoothstep(0.34, 0.375, angle));  // it is darker inside
    color += shown * 0.065 * rainbow((angle - 0.392) / 0.020);
    color += shown * 0.24 * beside * rainbow((angle - 0.415) / 0.024);
    color += shown * 0.014 * rainbow((angle - 0.812) / 0.030);
    color += shown * 0.05 * beside * smoothstep(0.42, 0.50, angle) * exp(-3.0 * (angle - 0.42));  // tails

    color += vec3(9.0, 8.6, 7.6) * smoothstep(0.99955, 0.99975, towardSun);
    outColor = vec4(toScreen(color), 1.0);
}
