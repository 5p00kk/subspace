// The old computer, see terminal.hpp. It is drawn as a tree with other colours. Joined after
// sand.glsl.

uniform sampler2D screenPicture;  // only its green counts
uniform bool screenIsOn;
uniform float screenGlitch;       // from 0 to 1, how badly the picture is torn apart
uniform float screenPower;        // below 1 the picture collapses
uniform vec4 keyLights;           // how brightly each coloured key shines, from 0 to 1
uniform float cableLight;         // the same for the cable

const vec3 keyColors[4] = vec3[4](vec3(0.46, 0.45, 0.42), vec3(0.46, 0.27, 0.030), vec3(0.055, 0.210, 0.055), vec3(0.035, 0.090, 0.330));

// These must match terminal.cpp.
const vec3 screenCenter = vec3(0.0, 1.46, 0.19);
const vec2 screenHalf = vec2(0.4584, 0.36);
const float screenTilt = 0.12;
const float screenBulge = 0.035;

const vec3 phosphor = dark ? vec3(0.56, 0.17, 1.0) : onMoon ? vec3(0.12, 0.48, 1.0) : vec3(0.13, 1.0, 0.27);

bool isTerminal(vec2 uv)
{
    return uv.x >= 19.0;
}

// How much moss covers a place. More of it where water stays: on top, and low down.
float mossOn(vec3 local, float facingUp)
{
    float patches = 0.60 * softNoise(local * 6.0 + 3.0) + 0.28 * softNoise(local * 17.0) + 0.12 * softNoise(local * 55.0);
    float wet = 0.34 * max(facingUp, 0.0) + 0.20 * smoothstep(0.7, 0.0, local.y) + 0.10 * smoothstep(1.7, 1.95, local.y);
    return smoothstep(0.55, 0.66, patches + wet);
}

vec3 mossPaint(vec3 local)
{
    float tufts = 0.5 * softNoise(local * 90.0) + 0.5 * softNoise(local * 230.0);
    if (dark)
    {
        return mix(vec3(0.10, 0.09, 0.12), vec3(0.62, 0.60, 0.66), tufts * tufts);  // mold
    }
    if (onMoon)
    {
        vec3 blue = mix(vec3(0.003, 0.007, 0.018), vec3(0.016, 0.036, 0.082), tufts);
        return mix(blue, vec3(0.022, 0.042, 0.064) * (0.4 + tufts), 0.45 * softNoise(local * 9.0 + 20.0));
    }
    vec3 color = mix(vec3(0.030, 0.052, 0.010), vec3(0.115, 0.170, 0.030), tufts);
    return mix(color, color.grb * vec3(0.9, 0.8, 0.6), 0.35 * softNoise(local * 9.0 + 20.0));
}

// What the tube sends out. "wide" is how much of the picture one pixel covers.
vec3 tubeLight(vec2 way, vec2 wide)
{
    vec2 p = 2.0 * way - 1.0;
    p *= 1.0 + screenBulge * p.yx * p.yx;
    vec2 beyond = max(abs(p) - 1.0, 0.0);
    if (beyond.x + beyond.y > 0.0)
    {
        return vec3(0.0);
    }
    vec2 size = vec2(textureSize(screenPicture, 0));

    // Without power the picture first falls to a bright line, and then to a dot.
    vec2 shrunk = vec2(smoothstep(0.0, 0.35, screenPower), smoothstep(0.30, 1.0, screenPower));
    vec2 squeezed = p / max(shrunk, vec2(0.006, 0.012));
    if (max(abs(squeezed.x), abs(squeezed.y)) > 1.0)
    {
        return vec3(0.0);
    }
    float burning = 1.0 + 2.5 * smoothstep(1.0, 0.4, screenPower);
    vec2 place = 0.5 + 0.5 * squeezed;

    // A disturbed picture: a few stripes jump aside, it trembles, and some noise comes in.
    float noise = 0.0;
    if (screenGlitch > 0.0)
    {
        float moment = floor(lookTime * 14.0);
        float stripe = floor(place.y * 11.0 + 3.0 * randomIn(vec2(moment, 1.0)));
        float torn = step(1.0 - 0.35 * screenGlitch, randomIn(vec2(stripe, moment)));
        place.x += torn * screenGlitch * 0.16 * (randomIn(vec2(stripe, moment + 40.0)) - 0.5);
        place.x += 0.006 * screenGlitch * sin(70.0 * place.y + 60.0 * lookTime);
        place.y += 0.012 * screenGlitch * (randomIn(vec2(moment, 9.0)) - 0.5);
        vec2 grain = vec2(floor(place.x * 170.0), floor(place.y * 133.0));
        noise = screenGlitch * (0.07 + 0.16 * torn) * randomIn(grain + 7.0 * moment);
        burning *= 1.0 - 0.3 * screenGlitch * randomIn(vec2(floor(lookTime * 28.0), 2.0));
    }
    float level = max(log2(max(wide.x * size.x, wide.y * size.y)), 0.0);
    float text = textureLod(screenPicture, place, level).g + noise + 0.12 * max(burning - 1.0, 0.0);
    float halo = textureLod(screenPicture, place, max(level, 3.5)).g + 0.6 * textureLod(screenPicture, place, max(level, 5.5)).g;

    // Lines of the tube, unless they are too fine to see.
    float lines = 0.5 + 0.5 * cos(6.2832 * place.y * 133.0);
    float seen = 1.0 - smoothstep(0.12, 0.45, wide.y * 133.0);
    float edge = 1.0 - 0.45 * dot(p * p, p * p);
    return phosphor * (1.5 * text * (1.0 - 0.38 * seen * lines) + 0.24 * halo + 0.022) * edge * burning;
}

// Like lightSurface(). In the dark, the mold on the terminal shines on it.
vec3 lightTerminal(vec3 color, float facingSun, float facingUp, float lit, float open)
{
    vec3 light = lightSurface(color, facingSun, facingUp, lit, open, 0.0);
    return dark ? light + color * vec3(0.150, 0.145, 0.165) * open * (0.65 + 0.35 * facingUp) : light;
}

// Like treeColor().
vec3 terminalColor(vec3 local, vec2 uv, vec2 wide, float facingSun, float facingUp, float facingEye, float lit)
{
    float moss = mossOn(local, facingUp);
    if (uv.x >= 29.0)
    {
        // Moss creeps in from the edges of the glass.
        vec2 way = vec2(uv.x - 30.0, uv.y);
        vec2 toEdge = min(way, 1.0 - way) * screenHalf * 2.0;
        float creep = softNoise(local * 11.0) * 0.7 + softNoise(local * 38.0) * 0.3;
        float near = min(toEdge.x, toEdge.y) + 0.45 * max(toEdge.x, toEdge.y);
        moss = smoothstep(0.012, 0.0, near - 0.115 * max(creep - 0.30, 0.0));
        float rim = pow(1.0 - clamp(abs(facingEye), 0.0, 1.0), 4.0);
        vec3 glass = lightSurface(vec3(0.010, 0.014, 0.012), facingSun, facingUp, lit, 1.0, 0.0) + (dark ? 0.0 : 0.12) * rim;
        float dust = 0.012 * softNoise(local * 25.0);
        glass += lightTerminal(vec3(dust), facingSun, facingUp, lit, 1.0) + (screenIsOn ? tubeLight(way, wide) : vec3(0.0));
        return mix(glass, lightTerminal(mossPaint(local), facingSun, facingUp, lit, 1.0), moss);
    }

    float kind = round(uv.x);
    float rough = softNoise(local * 38.0);
    float dirt = 0.55 * softNoise(local * 4.0 + 7.0) + 0.45 * softNoise(local * vec3(23.0, 3.0, 23.0));
    vec3 color = onMoon ? vec3(0.040, 0.050, 0.066) : vec3(0.33, 0.29, 0.20);  // bluish metal, or yellowed plastic
    if (kind == 21.0)
    {
        color = vec3(0.022, 0.022, 0.020);
    }
    else if (kind == 22.0)
    {
        color = onMoon ? vec3(0.022, 0.028, 0.038) : vec3(0.115, 0.105, 0.085);
    }
    else if (kind == 23.0)
    {
        color = mix(vec3(0.105, 0.115, 0.105), vec3(0.17, 0.065, 0.024), smoothstep(0.42, 0.62, 0.6 * dirt + 0.4 * rough));  // rust
        color = onMoon ? vec3(0.026, 0.032, 0.042) * (0.6 + 0.7 * rough) : color;
    }
    else if (kind >= 25.0)
    {
        color = keyColors[int(kind) - 25];
    }
    else if (kind == 24.0)
    {
        color = vec3(0.018);
    }
    color *= (0.88 + 0.24 * rough) * mix(0.42, 1.0, smoothstep(0.25, 0.62, dirt));

    // Slots that let the heat out, on the sides behind the front.
    vec3 fromScreen = local - screenCenter;
    if (kind == 20.0 && abs(facingUp) < 0.5 && fromScreen.z < -0.06 && fromScreen.z > -0.21 && abs(fromScreen.x) > 0.5 && fromScreen.y > -0.25 && fromScreen.y < 0.28)
    {
        color *= 1.0 - 0.8 * smoothstep(0.1, 0.4, sin(fromScreen.y * 150.0));
    }

    color = mix(color, mossPaint(local), moss * (kind == 22.0 ? 0.55 : kind >= 25.0 ? 0.12 : 1.0));
    float open = kind == 21.0 ? 0.5 : 1.0;
    vec3 light = lightTerminal(color, facingSun, facingUp, lit, open);

    // The tube shines on what is around it.
    vec2 outside = max(abs(fromScreen.xy) - screenHalf, 0.0);
    float away = length(vec3(outside, max(fromScreen.z, 0.0)));
    float glow = screenIsOn && fromScreen.z > -0.10 ? (kind == 21.0 ? 0.45 : 0.25) * screenPower * exp(-7.0 * away) : 0.0;
    light += kind >= 25.0 ? keyColors[int(kind) - 25] * (0.10 + 0.75 * keyLights[int(kind) - 25]) : vec3(0.0);
    light += kind == 24.0 ? vec3(0.24, 0.035, 0.020) * cableLight : vec3(0.0);
    return light + color * phosphor * glow * (onMoon ? 3.0 : 1.0);  // it is darker there
}
