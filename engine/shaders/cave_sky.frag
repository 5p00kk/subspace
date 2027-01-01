// The evening sky through the hole, and black everywhere else. Joined after cave.glsl.

in vec2 screen;

uniform vec2 halfView;
uniform mat4 worldFromCamera;

out vec4 outColor;

void main()
{
    vec3 direction = normalize(mat3(worldFromCamera) * vec3((screen * 2.0 - 1.0) * halfView, -1.0));
    vec3 from = worldFromCamera[3].xyz;

    // Nothing but what is above the hole.
    vec2 there = from.xz + direction.xz * (roofHeight - from.y) / max(direction.y, 0.01) - caveSlant * (roofHeight - aimHeight);
    vec3 sky = length(there) < 1.4 * holeSize ? caveSky(direction) : vec3(0.0);
    outColor = vec4(toScreen(caveAir(sky, from, from + 40.0 * direction)), 1.0);
}
