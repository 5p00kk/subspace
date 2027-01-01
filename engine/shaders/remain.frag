// The picture of the world that we have just left, over the one we are in now. It turns with us.

in vec2 screen;

uniform sampler2D before;
uniform mat3 intoBefore;  // from the camera's frame now to the one it was taken in
uniform vec2 halfView;
uniform float remains;    // from 0 to 1, how much of it is left

out vec4 outColor;

void main()
{
    // Where the same direction was in that picture, if it was in there at all.
    vec3 direction = intoBefore * vec3((2.0 * screen - 1.0) * halfView, -1.0);
    vec2 there = 0.5 + 0.5 * direction.xy / max(-direction.z, 1e-3) / halfView;
    vec2 inside = smoothstep(vec2(0.0), vec2(0.05), 0.55 - abs(there - 0.5)) * step(0.0, -direction.z);
    outColor = vec4(texture(before, there).rgb, remains * inside.x * inside.y);
}
