// A small white ball, which looks the same from everywhere.

layout(location = 0) in vec4 inDot;  // place and radius

out vec2 way;  // from the middle, 1 at the edge
flat out float light;

void main()
{
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    way = corners[gl_VertexID];
    vec4 seen = inCamera(vec4(inDot.xyz, 1.0));
    seen = bentRadius > 0.0 ? seen : ontoSpace(seen);
    vec4 middle = projection * seen;

    // Never smaller than a pixel, or it would flicker. Instead it gets as dark as the twigs.
    vec2 radius = scale * inDot.w / unitsPerRadius * vec2(projection[0][0], projection[1][1]);
    vec2 least = 0.9 * middle.w / halfScreen;
    light = clamp(radius.y / least.y, 0.6, 1.0);
    radius = max(radius, least);
    gl_Position = middle + vec4(way * radius, 0.0, 0.0);
}
