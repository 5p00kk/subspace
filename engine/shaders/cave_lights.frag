// See cave_lights.vert. Added to what is there.

in vec2 corner;
flat in float brightness;

uniform float outage;

out vec4 outColor;

void main()
{
    float r = length(corner);
    float light = 0.9 * exp(-40.0 * r * r) + 0.22 * pow(max(1.0 - r, 0.0), 2.0);
    outColor = vec4(vec3(0.16, 0.58, 1.0) * light * brightness + vec3(0.5) * exp(-90.0 * r * r) * brightness, 1.0);
    outColor.rgb *= 1.0 - outage;
}
