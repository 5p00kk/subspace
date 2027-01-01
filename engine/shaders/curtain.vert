// The curtain before the door of the lab, made without any vertex data. Joined after project.glsl,
// plant_place.glsl and cloth.glsl.

uniform int part;        // must match raster_renderer.cpp: what is behind, the cloth, and its rail
uniform float halfOpen;  // the gap, in units

out vec3 onCurtain;    // from the foot of the gap
out vec2 cloth;        // where on the cloth, before it was pushed aside
out float squeeze;

const float halfWidth = 1.62;
const float top = 3.20;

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
        onCurtain = vec3((2.0 * corner.x - 1.0) * 1.30, 2.95 * corner.y, 0.02);
    }
    else if (part == 1)
    {
        // Two halves of 90 columns and 16 rows each.
        int column = cell % 90;
        int line = cell / 90 % 16;
        float side = cell < 90 * 16 ? -1.0 : 1.0;
        float across = (float(column) + corner.x) / 90.0;
        float up = (float(line) + corner.y) / 16.0;

        // It is held at the top, and gives way below, as if somebody leaned into it.
        float gap = halfOpen * (1.0 - smoothstep(0.45, 1.0, up) * 0.88);
        squeeze = (halfWidth - gap) / halfWidth;
        cloth = vec2(side * halfWidth * across, top * up);
        float deep = mix(0.115, 0.055, smoothstep(0.55, 1.0, up)) * pleatAt(cloth.x, cloth.y, 0.36);
        float sway = 0.012 * sin(1.1 * float(side) + 0.9 * cloth.x) * (1.0 - up);
        onCurtain = vec3(side * mix(gap, halfWidth, across), 0.015 + cloth.y, 0.05 + deep + sway);
    }
    else
    {
        // A round rod, seen from before.
        onCurtain = vec3((2.0 * corner.x - 1.0) * (halfWidth + 0.14), top + 0.035 * (2.0 * corner.y - 1.0), 0.19);
        cloth = vec2(0.0, 2.0 * corner.y - 1.0);
    }
    gl_Position = projection * modelView * cornerInSpace(turned(onCurtain));
}
