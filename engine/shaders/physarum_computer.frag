// The same. Unlike terminal.glsl it is clean and its letters are amber. Joined after look.glsl,
// physarum_lab.glsl and physarum_light.glsl.

uniform vec3 eye;
uniform sampler2D screenPicture;  // only its green counts
uniform float power;  // from 0 for off to 1, and the picture opens up between that
uniform float screenNear;  // from 0 to 1, how far someone has come to read it. The picture bulges less then

in vec3 local;
in vec3 worldPosition;
in vec3 normal;
in vec2 uv;  // u is the kind of surface, or on the glass 30 plus the way across

out vec4 outColor;

// These must match terminal.cpp.
const vec3 screenCenter = vec3(0.0, 1.46, 0.19);
const vec2 glassHalf = vec2(0.4584, 0.36);
const float screenBulge = 0.035;

const vec3 phosphor = vec3(1.0, 0.43, 0.06);

vec3 tubeLight(vec2 way)
{
    vec2 wide = fwidth(way);
    vec2 p = 2.0 * way - 1.0;
    p *= 1.0 + screenBulge * (1.0 - 0.5 * screenNear) * p.yx * p.yx;
    p.y /= max(smoothstep(0.25, 0.8, power), 0.01);
    if (power <= 0.0 || max(abs(p.x), abs(p.y)) > 1.0)
    {
        return vec3(0.0);
    }
    vec2 place = 0.5 + 0.5 * p;
    vec2 size = vec2(textureSize(screenPicture, 0));
    float level = max(log2(max(wide.x * size.x, wide.y * size.y)), 0.0);
    float text = textureLod(screenPicture, place, level).g;
    float halo = textureLod(screenPicture, place, max(level, 3.5)).g + 0.6 * textureLod(screenPicture, place, max(level, 5.5)).g;

    // Lines of the tube, unless they are too fine to see.
    float lines = 0.5 + 0.5 * cos(6.2832 * place.y * 133.0);
    float seen = 1.0 - smoothstep(0.12, 0.45, wide.y * 133.0);
    float edge = 1.0 - 0.45 * dot(p * p, p * p);
    return phosphor * (1.3 * text * (1.0 - 0.38 * seen * lines) + 0.13 * halo + 0.012 + 1.5 * (1.0 - smoothstep(0.25, 0.7, power))) * edge * smoothstep(0.0, 0.2, power);
}

void main()
{
    vec3 facing = normalize(normal);
    vec3 direction = normalize(worldPosition - eye);
    vec3 light = roomLight(worldPosition, facing);
    if (uv.x >= 29.0)
    {
        float rim = pow(1.0 - clamp(-dot(direction, facing), 0.0, 1.0), 4.0);
        vec3 glass = 0.012 * light + 0.05 * rim * lampColor + tubeLight(vec2(uv.x - 30.0, uv.y));
        outColor = vec4(toScreen(glass), 1.0);
        return;
    }

    float kind = round(uv.x);
    vec3 paint = kind == 21.0 ? vec3(0.020)                       // around the glass
                 : kind == 22.0 ? vec3(0.16, 0.15, 0.13)          // keys
                 : kind == 23.0 ? vec3(0.055, 0.060, 0.065)       // the post
                 : kind == 24.0 ? vec3(0.015) : vec3(0.86, 0.60, 0.050);  // the case is as yellow as the letters
    paint *= 0.93 + 0.14 * softNoise(local * 30.0);

    // Slots that let the heat out, on the sides behind the front.
    vec3 fromScreen = local - screenCenter;
    if (kind == 20.0 && abs(facing.y) < 0.5 && fromScreen.z < -0.06 && fromScreen.z > -0.21 && abs(fromScreen.x) > 0.5 && fromScreen.y > -0.25 && fromScreen.y < 0.28)
    {
        paint *= 1.0 - 0.8 * smoothstep(0.1, 0.4, sin(fromScreen.y * 150.0));
    }
    vec3 color = paint * light;

    // The head is above the post and keeps the light of the lamps away.
    if (kind == 23.0)
    {
        color *= mix(1.0, 0.45, smoothstep(0.5, 1.0, local.y));
    }

    // The tube shines on what is around it.
    vec2 outside = max(abs(fromScreen.xy) - glassHalf, 0.0);
    float away = length(vec3(outside, max(fromScreen.z, 0.0)));
    float glow = fromScreen.z > -0.10 ? 0.11 * power * exp(-6.0 * away) : 0.0;
    outColor = vec4(toScreen(color + paint * phosphor * glow), 1.0);
}
