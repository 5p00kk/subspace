// The old computer, see terminal.hpp. It is drawn as a tree with other colours. Joined after
// sand.glsl.

uniform sampler2D screenPicture;  // only its green counts
uniform bool screenIsOn;
uniform float screenGlitch;       // from 0 to 1, how badly the picture is torn apart
uniform float screenPower;        // below 1 the picture collapses
uniform float screenAlone;        // from 0 to 1, how little the glass shows of the light around it
uniform bool screenIsPlain;       // white on black, in every look
uniform float keyLights[5];       // how brightly each coloured key shines, from 0 to 1
uniform float cableLight;         // the same for the cable
uniform float sinceSparks;        // seconds since sparks flew out of the socket, or below 0

const vec3 keyColors[5] = vec3[5](vec3(0.46, 0.45, 0.42), vec3(0.46, 0.27, 0.030), vec3(0.055, 0.210, 0.055), vec3(0.035, 0.090, 0.330), vec3(0.420, 0.040, 0.030));

// These must match terminal.cpp.
const vec3 screenCenter = vec3(0.0, 1.46, 0.19);
const vec2 screenHalf = vec2(0.4584, 0.36);
const float screenTilt = 0.12;

// Pale colours, which are easier on the eyes.
const vec3 phosphor = dark ? vec3(0.72, 0.52, 1.0) : onMoon ? vec3(0.42, 0.70, 1.0) : onMountain ? vec3(0.93, 0.97, 1.0) : inDesert ? vec3(0.80, 0.58, 0.35) : vec3(0.45, 0.95, 0.55);
const float screenPaper = onMountain ? 0.75 : 0.60;  // how bright it is where the letters are dark

bool isTerminal(vec2 uv)
{
    return uv.x >= 19.0;
}

// How much moss covers a place. More of it where water stays: on top, and low down.
float mossOn(vec3 local, float facingUp)
{
    float patches = 0.60 * softNoise(local * 6.0 + 3.0) + 0.28 * softNoise(local * 17.0) + 0.12 * softNoise(local * 55.0);
    float wet = 0.34 * max(facingUp, 0.0) + 0.20 * smoothstep(0.7, 0.0, local.y) + 0.10 * smoothstep(1.7, 1.95, local.y);
    if (onMountain)
    {
        return smoothstep(0.66, 0.76, 0.55 * patches + 0.62 * max(facingUp, 0.0) + 0.25 * smoothstep(0.25, 0.0, local.y));  // snow
    }
    if (inDesert)
    {
        return smoothstep(0.62, 0.74, 0.50 * patches + 0.55 * max(facingUp, 0.0) + 0.30 * smoothstep(0.35, 0.0, local.y));  // sand
    }
    return smoothstep(0.55, 0.66, patches + wet);
}

vec3 mossPaint(vec3 local)
{
    float tufts = 0.5 * softNoise(local * 90.0) + 0.5 * softNoise(local * 230.0);
    if (dark)
    {
        return mix(vec3(0.10, 0.09, 0.12), vec3(0.62, 0.60, 0.66), tufts * tufts);  // mold
    }
    if (onMountain)
    {
        return vec3(0.80, 0.82, 0.86) * (0.85 + 0.15 * tufts);
    }
    if (inDesert)
    {
        return vec3(0.56, 0.36, 0.17) * (0.80 + 0.35 * tufts);
    }
    if (onMoon)
    {
        vec3 blue = mix(vec3(0.003, 0.007, 0.018), vec3(0.016, 0.036, 0.082), tufts);
        return mix(blue, vec3(0.022, 0.042, 0.064) * (0.4 + tufts), 0.45 * softNoise(local * 9.0 + 20.0));
    }
    vec3 color = mix(vec3(0.030, 0.052, 0.010), vec3(0.115, 0.170, 0.030), tufts);
    return mix(color, color.grb * vec3(0.9, 0.8, 0.6), 0.35 * softNoise(local * 9.0 + 20.0));
}

// Round patches of bluish lichen: how much of it covers a place, and its colour. They are paler at their
// edges, and the old ones are dark and crumbly inside.
vec4 lichenOn(vec3 local)
{
    vec3 color = vec3(0.0);
    float covers = 0.0;
    float colony = smoothstep(0.42, 0.72, softNoise(local * 3.1 + 13.0));  // it grows in a few places, not everywhere
    if (colony <= 0.0)
    {
        return vec4(0.0);
    }
    float ragged = softNoise(local * 42.0) - 0.5;
    float crumbs = softNoise(local * 210.0);
    for (int size = 0; size < 2; ++size)
    {
        vec3 place = local * (size == 0 ? 7.0 : 17.0) + 5.0 * float(size);
        vec3 corner = floor(place - 0.5);
        for (int i = 0; i < 8; ++i)
        {
            vec3 cell = corner + vec3(i & 1, (i >> 1) & 1, i >> 2);
            vec2 key = cell.xy + cell.z * vec2(37.0, 17.0);
            float chance = randomIn(key + 3.0);
            if (chance > (size == 0 ? 0.85 : 0.75) * colony)
            {
                continue;
            }
            vec3 middle = cell + 0.5 + 0.35 * (vec3(randomIn(key), randomIn(key + 11.0), randomIn(key + 23.0)) - 0.5);
            float part = length(place - middle) / (0.20 + 0.42 * randomIn(key + 31.0)) + 0.95 * ragged;
            float on = (1.0 - smoothstep(0.90, 1.0, part)) * smoothstep(0.16, 0.30, crumbs + 0.3 * part);
            vec3 inner = mix(vec3(0.085, 0.215, 0.330), vec3(0.150, 0.330, 0.370), randomIn(key + 47.0));
            vec3 paint = mix(inner, vec3(0.430, 0.600, 0.690), smoothstep(0.55, 0.95, part)) * (0.70 + 0.60 * crumbs);
            color = mix(color, paint, on);
            covers = max(covers, on);
        }
    }
    return vec4(color, covers);
}

// Sandstone: thin, nearly level layers of sand, pressed into thicker beds. The wind wears the soft ones away
// and leaves pits. "tilt" is how much the surface leans back there, because hard layers stand out.
vec3 sandstoneAt(vec3 local, out float tilt)
{
    float high = local.y + 0.03 * local.x + 0.02 * local.z + 0.012 * softNoise(local * 5.0);
    float beds = high * 7.0;
    float bed = floor(beds);
    float slant = 0.16 * (randomIn(vec2(bed, 3.0)) - 0.5);
    float layer = (high + slant * (local.x + local.z)) * 60.0;
    float coarse = softNoise(vec2(0.5 * layer, bed));
    float fine = softNoise(vec2(1.7 * layer, bed + 40.0));
    float blotch = softNoise(local * 7.0 + 11.0);

    vec3 color = mix(vec3(0.56, 0.385, 0.215), vec3(0.66, 0.49, 0.30), 0.55 * randomIn(vec2(bed, 8.0)) + 0.45 * coarse);
    color = mix(color, vec3(0.53, 0.295, 0.150), 0.35 * smoothstep(0.45, 0.80, blotch));  // a little iron
    color *= 0.92 + 0.13 * fine;

    // Coarse grains, some of them dark and some bright.
    float grain = 0.55 * softNoise(local * 210.0) + 0.45 * softNoise(local * 420.0);
    color *= 0.66 + 0.68 * grain;

    // Small pits, more of them in the softer layers, and a worn seam between two beds.
    float pit = smoothstep(0.74, 0.86, softNoise(local * 62.0) + 0.16 * (0.5 - coarse));
    float seam = (1.0 - smoothstep(0.0, 0.07, fract(beds) + 0.05 * (softNoise(local * 40.0) - 0.5))) * smoothstep(0.25, 0.55, softNoise(local * 6.0 + bed));
    tilt = clamp(1.3 * (coarse - softNoise(vec2(0.5 * layer + 0.3, bed))) + 0.9 * (grain - 0.5) - 0.5 * seam, -0.6, 0.6);
    return color * (1.0 - 0.45 * pit) * (1.0 - 0.45 * seam);
}

// What the tube sends out. "wide" is how much of the picture one pixel covers.
vec3 tubeLight(vec2 way, vec2 wide)
{
    vec2 p = 2.0 * way - 1.0;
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
    float text = max(textureLod(screenPicture, place, level).g + noise + 0.12 * max(burning - 1.0, 0.0), 0.0);
    if (screenIsPlain)
    {
        return vec3(0.75, 0.74, 0.70) * text;
    }

    // Nothing but the letters on an even ground, so that it is easy to read.
    return phosphor * (inDesert || onMountain ? screenPaper * pow(text, 1.9) + 0.012 : 0.95 * text + 0.010) * burning;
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
    if (uv.x >= 29.5)
    {
        // Without moss or dust, as someone wants to read it. While it is on it shows nothing of the light around it either.
        vec2 way = vec2(uv.x - 30.0, uv.y);
        if (screenIsOn)
        {
            return tubeLight(way, wide);
        }
        float rim = pow(1.0 - clamp(abs(facingEye), 0.0, 1.0), 4.0);
        vec3 glass = lightSurface(onMountain ? vec3(0.20, 0.22, 0.23) : inDesert ? vec3(0.22, 0.17, 0.11) : vec3(0.010, 0.014, 0.012), facingSun, facingUp, lit, 1.0, 0.0) + (dark ? 0.0 : 0.12) * rim;
        return (1.0 - screenAlone) * glass;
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
        color *= lab ? mix(0.30, 1.3, keyLights[int(kind) - 25]) : 1.0;  // it is so bright there that they would always seem to shine
    }
    else if (kind == 24.0)
    {
        color = vec3(0.018);
    }
    if (onMountain)
    {
        // White all over, and hardly dirty.
        color = kind == 21.0 ? vec3(0.34, 0.36, 0.38) : kind == 22.0 ? vec3(0.30, 0.33, 0.37) : kind == 24.0 ? vec3(0.40) : kind == 25.0 ? vec3(0.85) : kind > 25.0 ? color : vec3(0.74, 0.76, 0.78);
        dirt = 0.5 + 0.5 * dirt;
    }
    if (inDesert && kind != 24.0)
    {
        // Carved out of one block, and the keys out of smaller pieces. Theirs is the only paint.
        float tilt;
        vec3 stone = sandstoneAt(local, tilt);
        color = kind >= 25.0 ? mix(1.15 * color, stone, 0.18 + 0.45 * smoothstep(0.55, 0.70, rough)) : stone * (kind == 21.0 ? 0.72 : 1.0);
        if (kind == 22.0)
        {
            color = mix(stone, vec3(0.70, 0.54, 0.35), 0.65);  // a paler stone
        }
        else if (kind == 20.0 && local.z > 0.26 && local.y < 1.06 && facingUp > 0.5)
        {
            color *= 0.30;  // the gaps between the keys
        }
        float upright = 1.0 - abs(facingUp);
        facingUp += 0.55 * tilt * upright;
        facingSun += 0.35 * tilt * upright;
        dirt = 0.6 + 0.4 * dirt;
    }
    else if (inDesert)
    {
        color = vec3(0.150, 0.092, 0.045);  // a rope
    }
    color *= (0.88 + 0.24 * rough) * mix(0.42, 1.0, smoothstep(0.25, 0.62, dirt));
    if (onMountain && (kind == 20.0 || kind == 21.0 || kind == 23.0))
    {
        vec4 lichen = lichenOn(local);
        color = mix(color, lichen.rgb, lichen.a);
    }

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
    float glow = screenIsOn && fromScreen.z > -0.10 ? (kind == 21.0 ? 0.16 : 0.10) * screenPower * exp(-7.0 * away) : 0.0;
    light += kind >= 25.0 ? keyColors[int(kind) - 25] * (0.10 + 0.75 * keyLights[int(kind) - 25]) : vec3(0.0);
    if (sinceSparks >= 0.0)
    {
        // They light up what is around the socket, and that needs no power.
        float flash = exp(-9.0 * sinceSparks) + step(0.34, sinceSparks) * 0.8 * exp(-11.0 * (sinceSparks - 0.34));
        float from = length(local - vec3(-0.10, 1.245, -0.50));
        stillShines += (color + 0.02) * vec3(0.75, 0.90, 1.0) * 7.0 * flash * exp(-5.5 * from);
        stillShines += vec3(1.0, 0.25, 0.05) * 0.5 * exp(-1.6 * sinceSparks) * exp(-32.0 * length(local - vec3(-0.10, 1.245, -0.44)));  // it glows on
    }
    light += kind == 24.0 ? vec3(0.24, 0.035, 0.020) * cableLight : vec3(0.0);
    return light + color * phosphor * glow * (onMoon ? 3.0 : 1.0);  // it is darker there
}
