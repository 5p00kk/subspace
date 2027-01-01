// A small lamp on the handle of every seat, drawn many times. Joined after cinema.glsl.

layout(location = 2) in vec4 seat;  // like in cinema_seat.vert

uniform mat4 view;
uniform mat4 projection;
uniform float pixel;       // how big one is, one unit away from us
uniform float brightness;
uniform vec3 eye;

out vec2 way;        // from the middle of the lamp to its edge at 1
out float strength;

void main()
{
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    way = corners[gl_VertexID];
    vec3 lamp = vec3(seat.x > 0.0 ? -0.375 : 0.375, 0.675, -0.19);  // must match cinema_seat.vert
    float c = cos(seat.w);
    float s = sin(seat.w);
    vec3 inHall = seat.xyz + vec3(c * lamp.x + s * lamp.z, lamp.y, -s * lamp.x + c * lamp.z);
    vec4 place = view * vec4(inHall, 1.0);
    float distance = length(place.xyz);

    // Never smaller than a few pixels, because it would flicker. Far away it gets weaker instead.
    float size = max(0.030, 1.8 * pixel * distance);
    strength = pow(0.030 / size, 0.55) * exp(-distance / 130.0);

    // While it is dark the far ones also shine past the seats in front of them.
    float night = 1.0 - smoothstep(0.0, 0.15, brightness);
    float nearer = max(0.45 * night, 0.04 / distance);

    // The rows are bent, so to the sides they get farther ahead than the wall with the screen. All
    // of that wall stays dark.
    if (inHall.z < screenMiddle.z)
    {
        float atWall = mix(eye.x, inHall.x, (screenMiddle.z - eye.z) / (inHall.z - eye.z));
        strength *= smoothstep(55.0, 85.0, abs(atWall));
    }
    vec4 before = vec4(place.xyz * (1.0 - nearer), 1.0);
    place.xy += size * way;
    gl_Position = projection * place;
    vec4 depth = projection * before;
    gl_Position.z = depth.z / depth.w * gl_Position.w;
}
