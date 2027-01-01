// The room with the slime mold, and its screen. Joined after look.glsl, physarum_lab.glsl,
// physarum_light.glsl and sliding_door.glsl.

uniform vec3 eye;
uniform vec2 computerPlace;  // along x and z
uniform float doorOpen;      // from 0 to 1
uniform float dimmed;  // from 0 to 1, for everything but the big screen

in vec3 worldPosition;
flat in vec3 normal;

out vec4 outColor;

// 1 on lines that are "wide" to each side and "apart" from each other, softened over a pixel.
float linesAt(float place, float apart, float wide)
{
    float pixel = max(fwidth(place), 1e-4);
    float away = abs(place - apart * round(place / apart));
    return (1.0 - smoothstep(max(wide - pixel, 0.0), wide + pixel, away)) * min(1.0, 2.0 * wide / pixel);
}

// The lamps themselves, "place" being on the ceiling. "blur" is in units.
float lampAt(vec2 place, float blur)
{
    vec2 inside = smoothstep(-blur, blur, vec2(lampHalfWidth, lampHalfLength) - abs(vec2(abs(place.x) - lampX, place.y)));
    return inside.x * inside.y;
}

// What the polished floor shows.
vec3 inFloor(vec3 place, vec3 direction)
{
    vec3 color = vec3(0.004, 0.005, 0.006);
    if (direction.z < 0.0)
    {
        float far = (screenMiddle.z - place.z) / direction.z;
        vec2 hit = (place + far * direction - screenMiddle).xy;
        float blur = 0.02 + 0.03 * far;  // the floor is not quite even
        vec2 inside = smoothstep(-blur, blur, screenHalf - abs(hit));
        color += inside.x * inside.y * screenAt(clamp(hit, -screenHalf, screenHalf), blur);
    }
    float up = (2.0 * roomHalf.y - place.y) / max(direction.y, 1e-3);
    vec2 above = (place + up * direction).xz;
    return color + lampColor * lampAt(above, 0.02 + 0.015 * up) * 0.8;
}

void main()
{
    vec3 direction = normalize(worldPosition - eye);
    if (part == 1)
    {
        vec2 place = (worldPosition - screenMiddle).xy;
        vec2 toEdge = screenHalf - abs(place);
        vec3 color = vec3(0.012) * (0.3 + lampLight(worldPosition, normal) * 8.0) * (1.0 - dimmed);
        if (normal.z > 0.5)
        {
            float pixel = fwidth(place.x) + fwidth(place.y);
            float inside = smoothstep(-pixel, pixel, min(toEdge.x, toEdge.y));
            vec2 at = 0.5 + 0.5 * place / screenHalf;
            color = mix(color, 1.5 * moldColor(texture(trail, at).r), inside);
        }
        outColor = vec4(toScreen(color), 1.0);
        return;
    }

    vec3 paint;
    float gloss = 0.0;
    float under = 1.0;  // the computer keeps some light away from the floor
    if (normal.y > 0.5)
    {
        // Big dark tiles.
        float gap = max(linesAt(worldPosition.x, 1.0, 0.006), linesAt(worldPosition.z, 1.0, 0.006));
        paint = mix(vec3(0.060, 0.066, 0.072), vec3(0.012), gap);
        gloss = 1.0 - 0.9 * gap;
        under = 1.0 - 0.75 * exp(-3.5 * max(length(worldPosition.xz - computerPlace) - 0.18, 0.0));
    }
    else if (normal.y < -0.5)
    {
        paint = vec3(0.10);
    }
    else
    {
        // Panels, and a darker strip along the floor.
        float along = abs(normal.x) > 0.5 ? worldPosition.z : worldPosition.x;
        float gap = max(linesAt(along + 1.0, 2.0, 0.008), linesAt(worldPosition.y - 1.2, 20.0, 0.008));
        float foot = 1.0 - smoothstep(0.0, 0.01, worldPosition.y - 0.14);
        paint = mix(vec3(0.30, 0.33, 0.33), vec3(0.055), max(gap, foot));
        if (normal.z < -0.5)
        {
            float pixel = max(max(fwidth(worldPosition.x), fwidth(worldPosition.y)), 1e-4);
            addSlidingDoor(worldPosition.xy, direction.xy / max(direction.z, 1e-3), doorOpen, pixel, paint);
        }
    }

    // Corners are a little darker, and so is the wall right behind the screen's case.
    vec3 room = roomHalf - abs(worldPosition - roomMiddle);
    vec3 near = (1.0 - abs(normal)) * 0.45 * exp(-1.8 * max(room, 0.0));
    float open = (1.0 - near.x) * (1.0 - near.y) * (1.0 - near.z);
    if (normal.z > 0.5)
    {
        vec2 beside = max(abs(worldPosition.xy - caseMiddle.xy) - caseHalf.xy, 0.0);
        open *= 1.0 - 0.6 * exp(-9.0 * length(beside));
    }

    vec3 color = paint * roomLight(worldPosition, normal) * open * under;
    if (gloss > 0.0)
    {
        float share = gloss * (0.05 + 0.75 * pow(1.0 - max(-dot(direction, normal), 0.0), 4.0));
        color = mix(color, inFloor(worldPosition, reflect(direction, normal)), share);
    }
    if (normal.y < -0.5)
    {
        color += lampColor * lampAt(worldPosition.xz, max(fwidth(worldPosition.x), 1e-3));
    }
    outColor = vec4(toScreen(color * (1.0 - dimmed)), 1.0);
}
