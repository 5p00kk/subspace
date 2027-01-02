// A line as wide as it is in the world, but never thinner than some pixels. OpenGL's own lines are too thin on large screens.

layout(location = 0) in vec4 inFrom;
layout(location = 1) in vec4 inTo;
layout(location = 2) in vec2 inLight;  // and its radius, in units

uniform float thickness;  // pixels, at least
uniform float fadeEnd;    // units; lines on the floor are gone there, or 0 if they never fade

noperspective out float across;  // pixels from its middle
noperspective out float halfWide;  // and how many there are to its edge
out float light;

// Half the width of the line, in pixels.
float halfWidthAt(vec4 seen)
{
    vec4 point = bentRadius > 0.0 ? seen : ontoSpace(seen);
    float away = max((projection * point).w, 1e-4);
    return max(0.5 * thickness, scale * inLight.y / unitsPerRadius * projection[1][1] * halfScreen.y / away);
}

float fading(vec4 seen)
{
    if (fadeEnd == 0.0)
    {
        return 1.0;
    }
    // How far away it is, in units. In hyperbolic space w is the cosh of that.
    float away = hyperbolic ? unitsPerRadius * acosh(max(seen.w, 1.0)) : length(seen.xyz / seen.w);
    return pow(1.0 - clamp(away / fadeEnd, 0.0, 1.0), 1.6);
}

void main()
{
    const vec2 corners[6] = vec2[6](vec2(0.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(0.0, -1.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    vec2 corner = corners[gl_VertexID];
    vec4 seenFrom = inCamera(inFrom);
    vec4 seenTo = inCamera(inTo);
    light = inLight.x * fading(corner.x < 0.5 ? seenFrom : seenTo);

    // Cut off what is behind us.
    vec4 from = projection * seenFrom;
    vec4 to = projection * seenTo;
    float fromFront = from.z + from.w;
    float toFront = to.z + to.w;
    if (fromFront <= 0.0 && toFront <= 0.0)
    {
        across = halfWide = 0.0;
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    vec4 wholeFrom = seenFrom;
    if (fromFront <= 0.0)
    {
        seenFrom = mix(seenFrom, seenTo, 1.001 * fromFront / (fromFront - toFront));
        from = projection * seenFrom;
    }
    if (toFront <= 0.0)
    {
        seenTo = mix(seenTo, wholeFrom, 1.001 * toFront / (toFront - fromFront));
        to = projection * seenTo;
    }

    vec2 a = halfScreen * from.xy / from.w;
    vec2 b = halfScreen * to.xy / to.w;
    vec2 along = b - a;
    along = dot(along, along) > 1e-6 ? normalize(along) : vec2(1.0, 0.0);
    halfWide = halfWidthAt(corner.x < 0.5 ? seenFrom : seenTo);
    light *= clamp(2.0 * halfWide, 0.3, 1.0);  // less than a pixel wide: darker instead
    halfWide = max(halfWide, 0.5);
    float wide = halfWide + 1.0;  // with room for a soft edge
    across = corner.y * wide;

    // A little longer, so that there are no gaps where two lines meet.
    vec2 place = (corner.x < 0.5 ? a - 0.8 * halfWide * along : b + 0.8 * halfWide * along) + across * vec2(-along.y, along.x);
    vec4 end = corner.x < 0.5 ? from : to;
    gl_Position = vec4(place / halfScreen * end.w, end.zw);
}
