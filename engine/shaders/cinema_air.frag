// The projector's light in the dusty air, added to the finished picture. Joined after
// cinema_light.glsl.

in vec2 screen;

uniform vec2 halfView;
uniform float lensShift;
uniform mat4 worldFromCamera;

out vec4 outColor;

void main()
{
    vec3 direction = normalize(mat3(worldFromCamera) * vec3((screen * 2.0 - 1.0) * halfView + vec2(0.0, lensShift), -1.0));
    vec3 from = eye - projector;
    float far = projector.z - photoMiddle.z;

    // The light is a pyramid. Cut our line of sight with each of its sides.
    vec2 low = (photoMiddle.xy - pictureHalf() - projector.xy) / far;
    vec2 high = (photoMiddle.xy + pictureHalf() - projector.xy) / far;
    vec4 sides[6] = vec4[6](vec4(1.0, 0.0, high.x, 0.0), vec4(-1.0, 0.0, -low.x, 0.0), vec4(0.0, 1.0, high.y, 0.0),
                            vec4(0.0, -1.0, -low.y, 0.0), vec4(0.0, 0.0, 1.0, 0.0), vec4(0.0, 0.0, -1.0, far));
    float begin = 0.0;
    float end = 250.0;
    for (int i = 0; i < 6; ++i)
    {
        float start = dot(from, sides[i].xyz) - sides[i].w;  // positive outside
        float change = dot(direction, sides[i].xyz);
        if (abs(change) < 1e-5)
        {
            end = start > 0.0 ? -1.0 : end;
        }
        else if (change > 0.0)
        {
            end = min(end, -start / change);
        }
        else
        {
            begin = max(begin, -start / change);
        }
    }

    vec3 light = vec3(0.0);
    if (end > begin)
    {
        const int steps = 12;
        float each = (end - begin) / float(steps);
        float shift = fract(52.9829 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.00584))));
        for (int i = 0; i < steps; ++i)
        {
            vec3 p = from + direction * (begin + (float(i) + shift) * each);
            float way = max(-p.z / far, 0.01);
            vec2 place = p.xy / way + projector.xy - photoMiddle.xy;
            float dust = 0.45 + 1.1 * softNoise(p * 0.22 + vec3(0.10, 0.03, 0.05) * lookTime);
            light += pictureAt(place, 5.0) * dust * each / (0.02 + way * way);
        }
        light *= 0.0011;
    }

    // The projector itself, far behind.
    float toward = max(dot(direction, normalize(-from)), 0.0);
    light += brightness * vec3(1.0, 0.95, 0.85) * (1.2 * smoothstep(0.999985, 0.999995, toward) + 0.10 * pow(toward, 4000.0));
    outColor = vec4(fade * pow(light, vec3(1.0 / 1.6)) * 0.55, 1.0);
}
