// Joined after cinema_light.glsl. It is added to what is there.

uniform float handleLight;

in vec2 way;
in float strength;

out vec4 outColor;

void main()
{
    float away = dot(way, way);
    float shape = exp(-5.0 * away) * (1.0 - smoothstep(0.6, 1.0, away));
    outColor = vec4(fade * handleLight * strength * shape * vec3(1.0, 0.62, 0.30), 0.0);
}
