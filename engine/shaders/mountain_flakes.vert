// Fine snow that the wind lifts from the ground and carries past us. Joined after project.glsl.

uniform float lookTime;  // seconds
uniform mat4 view;
uniform mat4 projection;
uniform vec3 eyePlace;  // in flat coordinates
uniform vec3 sunPlace;  // towards the sun
uniform float pixelAngle;

out float shine;

void main()
{
    float number = float(gl_VertexID);
    vec3 start = vec3(fract(number * 0.6180), fract(number * 0.7549 + 0.3), fract(number * 0.5698 + 0.7));
    vec3 reach = vec3(11.0, 4.6, 11.0);
    float quick = 0.6 + 0.8 * fract(number * 0.237);
    vec3 place = start * 2.0 * reach + lookTime * quick * vec3(0.85, -0.10, 0.40);
    place += 0.16 * vec3(sin(1.3 * lookTime * quick + number), sin(1.9 * lookTime * quick + 2.0 * number), cos(1.1 * lookTime * quick + number));
    vec3 low = vec3(eyePlace.x, 2.6, eyePlace.z) - reach;
    place = low + mod(place - low, 2.0 * reach);  // they come back on the other side

    vec4 inCamera = view * intoSpace(place);
    float away = max(-inCamera.z * unitsPerRadius, 0.05);
    float size = (0.0035 + 0.0045 * fract(number * 0.419)) / (away * pixelAngle);
    gl_PointSize = clamp(2.0 * size, 1.5, 9.0);
    float ahead = max(dot(normalize(place - eyePlace), sunPlace), 0.0);
    float turning = 0.5 + 0.5 * sin(5.0 * lookTime * quick + 7.0 * number);
    shine = min(size * size * 1.8, 1.0) * (0.14 + 0.35 * turning * turning + 1.3 * pow(ahead, 10.0));
    shine *= smoothstep(0.4, 1.2, away) * (1.0 - smoothstep(0.75, 1.0, length((place - eyePlace).xz) / reach.x));
    gl_Position = projection * (bentRadius > 0.0 ? bend(place) : inCamera);
}
