// The floor, the wall with the screen, the curtain and the display, made without any vertex data. Joined after
// cinema.glsl and cloth.glsl.

uniform int part;  // 0 to 4, must match cinema.cpp
uniform mat4 view;
uniform mat4 projection;

const float nearPart = 9.0;
const float curtainHeight = 34.0;

out vec3 worldPosition;
out vec2 cloth;  // where on the curtain at the back, or on the display
out float squeeze;

void main()
{
    const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
                                    vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    vec2 corner = corners[gl_VertexID % 6];
    int cell = gl_VertexID / 6;
    cloth = vec2(0.0);
    squeeze = 1.0;
    if (part == 0)
    {
        vec2 way = (vec2(cell % 120, cell / 120) + corner) / 120.0;
        float x = mix(-110.0, 110.0, way.x);
        float z = mix(-36.0, curtainZ + 0.6, way.y) - x * x / bend;
        worldPosition = vec3(x, floorHeight(vec2(x, z)), z);
    }
    else if (part == 1)
    {
        worldPosition = vec3(mix(-170.0, 170.0, corner.x), mix(-1.0, 70.0, corner.y), screenMiddle.z);
    }
    else if (part == 2)
    {
        // All along the back there is one dark curtain. In the middle its two halves meet, and there
        // we come through. Only the part around that has real folds, of 400 columns and 30 rows.
        int column = cell % 400;
        float side = column < 200 ? -1.0 : 1.0;
        float across = mix(-nearPart, nearPart, (float(column) + corner.x) / 400.0);
        float height = curtainHeight * pow((float(cell / 400) + corner.y) / 30.0, 2.4);
        cloth = vec2(across, height);

        // The halves hang together at the top and give way below. The cloth that is pushed aside
        // gathers next to the gap, so that its folds get narrower and deeper there.
        float free = max(1.0 - height / 7.0, 0.0);
        float gap = max((side < 0.0 ? 0.72 : 0.86) * pow(free, 1.35) + 0.03 * free * sin(1.1 * height + 1.3 * side), 0.0);
        float gathered = gap / 1.9 * exp(-abs(across) / 1.9);
        squeeze = 1.0 - gathered;
        float x = side * (abs(across) + 1.9 * gathered);

        float calm = 1.0 - smoothstep(0.75 * nearPart, nearPart, abs(across));
        float deep = calm * drapeAt(cloth).y / sqrt(squeeze);
        deep -= 0.16 * exp(-abs(across) / 0.06) * min(4.0 * free, 1.0);  // the edges are turned in
        float z = curtainZ - x * x / bend;
        worldPosition = vec3(x, floorHeight(vec2(x, z)) + 0.015 + height, z - deep);
    }
    else if (part == 3)
    {
        float side = cell < 60 ? -1.0 : 1.0;
        float x = side * mix(nearPart, 125.0, (float(cell % 60) + corner.x) / 60.0);
        float z = curtainZ - x * x / bend;
        cloth = vec2(x, curtainHeight * corner.y);
        worldPosition = vec3(x, floorHeight(vec2(x, z)) + cloth.y, z);
    }
    if (part == 4)
    {
        cloth = (2.0 * corner - 1.0) * captionHalf;
        worldPosition = captionMiddle + cloth.x * captionRight + cloth.y * captionUp;
    }
    gl_Position = projection * view * vec4(worldPosition, 1.0);
}
