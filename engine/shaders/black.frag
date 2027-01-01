// Darkness that is simply laid over the finished picture.

uniform float black;        // from 0 to 1
uniform float blackAround;  // the same, but not for the area between four corners
uniform vec2 corners[4];    // counterclockwise, from -1 to 1 across the picture
uniform vec2 pictureSize;

out vec4 outColor;

// How far a place is beyond the edge from one corner to the next, going around counterclockwise.
float beyond(vec2 place, vec2 from, vec2 to)
{
    vec2 along = normalize(to - from);
    return dot(place - from, vec2(along.y, -along.x));
}

void main()
{
    float dark = black;
    if (blackAround > 0.0)
    {
        vec2 stretch = vec2(pictureSize.x / pictureSize.y, 1.0);
        vec2 place = (2.0 * gl_FragCoord.xy / pictureSize - 1.0) * stretch;
        float away = -1000.0;
        for (int i = 0; i < 4; ++i)
        {
            away = max(away, beyond(place, corners[i] * stretch, corners[(i + 1) % 4] * stretch));
        }

        // The frame right beside it still catches some light, unless all of it is black.
        float all = clamp(blackAround - 1.0, 0.0, 1.0);
        away += 0.05 * all;
        dark = max(dark, min(blackAround, 1.0) * (1.0 - 0.45 * (1.0 - all) * exp(-14.0 * max(away, 0.0))) * smoothstep(-0.02, 0.03, away));
    }
    outColor = vec4(0.0, 0.0, 0.0, dark);
}
