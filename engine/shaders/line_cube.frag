// White letters on black. See also terminal.glsl, which has the screen of the other looks.

uniform sampler2D screenPicture;  // only its green counts
uniform bool screenIsOn;
uniform float screenGlitch;       // from 0 to 1, how badly the picture is torn apart
uniform float screenPower;        // below 1 the picture collapses
uniform float keyLights[5];       // how much we look at each of the keys that lead somewhere, from 0 to 1

const vec3 keyColors[5] = vec3[5](vec3(1.0, 1.0, 1.0), vec3(1.0, 0.72, 0.10), vec3(0.25, 0.95, 0.30), vec3(0.20, 0.45, 1.0), vec3(1.0, 0.18, 0.12));

in vec3 onScreen;

out vec4 outColor;

void main()
{
    outColor = vec4(0.0, 0.0, 0.0, 1.0);
    if (onScreen.z > 1.5)
    {
        // White like everything here, until we look at it.
        int key = clamp(int(onScreen.z - 1.5), 0, 4);
        outColor.rgb = mix(vec3(0.70), keyColors[key], smoothstep(0.0, 0.7, keyLights[key]));
        return;
    }
    vec2 place = 2.0 * onScreen.xy - 1.0;
    place /= max(vec2(smoothstep(0.0, 0.35, screenPower), smoothstep(0.30, 1.0, screenPower)), vec2(0.006, 0.012));
    vec2 wide = fwidth(onScreen.xy) * vec2(textureSize(screenPicture, 0));
    if (!screenIsOn || onScreen.z < 0.5 || max(abs(place.x), abs(place.y)) > 1.0)
    {
        return;
    }
    place = 0.5 + 0.5 * place;
    float moment = floor(lookTime * 14.0);
    float stripe = floor(place.y * 23.0);
    place.x += step(1.0 - 0.5 * screenGlitch, randomIn(vec2(stripe, moment))) * screenGlitch * 0.3 * (randomIn(vec2(stripe, moment + 40.0)) - 0.5);
    float text = textureLod(screenPicture, place, max(log2(max(wide.x, wide.y)), 0.0)).g;
    outColor.rgb = vec3(0.95 * pow(max(text, 0.0), 0.65));  // so that the dim words are easy to read too
}
