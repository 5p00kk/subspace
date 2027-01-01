// Little lights in the dark, see makeCaveLights(). Joined after project.glsl.

layout(location = 0) in vec4 inPosition;  // of its middle, and how big it is
layout(location = 1) in vec4 inNormal;    // the corner, and when it twinkles

uniform mat4 view;
uniform mat4 projection;
uniform float pixelSize;  // of a pixel, at distance 1
uniform float lookTime;

out vec2 corner;
flat out float brightness;

void main()
{
    vec4 middle = bentRadius > 0.0 ? bend(inPosition.xyz) : view * intoSpace(inPosition.xyz);
    float distance = unitsPerRadius * length(middle.xyz);  // as far away as it looks
    vec3 place = middle.xyz / middle.w;

    // The glow is wider than the light itself, and never smaller than a few pixels.
    float size = max(4.0 * inPosition.w / distance, 3.0 * pixelSize) * length(place);
    corner = inNormal.xy;
    brightness = (0.55 + 0.45 * sin(0.7 * lookTime + inNormal.z) * sin(0.31 * lookTime + 2.7 * inNormal.z)) * smoothstep(9.0, 16.0, length(inPosition.xz));
    gl_Position = projection * vec4(place + vec3(size * corner, 0.0), 1.0);
}
