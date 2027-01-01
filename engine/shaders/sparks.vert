// Sparks that fly out of the socket of a terminal, made without any vertex data: a short streak for each. Joined after
// project.glsl and plant_place.glsl.

uniform float since;     // seconds since the first burst
uniform vec2 pixel;      // the size of one, from -1 to 1 across the picture
uniform float thickness;  // in pixels

out float heat;  // 1 when it flies off, 0 when it is gone
out float across;

// These must match terminal.cpp and raster_renderer.cpp.
const vec3 socket = vec3(-0.10, 1.245, -0.44);
const int firstBurst = 44;
const float secondBurst = 0.34;  // seconds

float chance(int spark, float number)
{
    return fract(sin(float(spark) * 12.9898 + number * 78.233) * 43758.5453);
}

vec4 seen(vec3 start, vec3 speed, float time)
{
    vec3 place = start + speed * time + vec3(0.0, -4.9, 0.0) * time * time;
    place.y = place.y < 0.015 ? 0.015 - 0.3 * max(place.y, -0.4) : place.y;  // they jump off the floor
    return projection * (modelView * cornerInSpace(scale * turned(place)));
}

void main()
{
    const vec2 corners[6] = vec2[6](vec2(0.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(0.0, -1.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    vec2 corner = corners[gl_VertexID % 6];
    int spark = gl_VertexID / 6;
    float time = since - (spark < firstBurst ? 0.0 : secondBurst) - 0.03 * chance(spark, 5.0);
    float life = mix(0.18, 0.95, pow(chance(spark, 4.0), 1.6));
    across = corner.y;
    heat = time > 0.0 ? 1.0 - time / life : 0.0;
    if (heat <= 0.0)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    float angle = 6.2832 * chance(spark, 1.0);
    float aside = mix(0.15, 1.25, chance(spark, 2.0));
    vec3 speed = mix(0.9, 3.4, chance(spark, 3.0)) * normalize(vec3(aside * cos(angle), aside * sin(angle) + 0.25, -1.0));
    vec4 front = seen(socket, speed, time);
    vec4 back = seen(socket, speed, max(time - 0.022, 0.0));
    vec2 way = (front.xy / front.w - back.xy / back.w) / pixel;
    way = length(way) > 0.01 ? normalize(way) : vec2(1.0, 0.0);
    gl_Position = corner.x > 0.5 ? front : back;
    gl_Position.xy += thickness * corner.y * vec2(-way.y, way.x) * pixel * gl_Position.w;
    gl_Position = min(front.w, back.w) < 0.05 ? vec4(2.0, 2.0, 2.0, 1.0) : gl_Position;
}
