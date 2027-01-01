// A camera made of leaves, see leaf_camera.cpp. Joined after trees.glsl.

in vec3 local;
in vec3 inCamera;
in vec3 facing;
in vec2 onSurface;

uniform vec3 cameraSun;
uniform vec3 cameraUp;
uniform mat4 worldFromCamera;

out vec4 outColor;

void main()
{
    vec3 direction = normalize(inCamera);
    vec3 normal = normalize(facing);
    normal *= dot(normal, direction) > 0.0 ? -1.0 : 1.0;
    float kind = round(onSurface.x);
    float grit = softNoise(local * 900.0);
    vec3 color;
    vec3 mirror = vec3(0.0);
    float open = 1.0;
    float gloss = 0.0;
    if (onSurface.x < 5.0)
    {
        // Like the leaves of trees, but some have turned yellow and brown.
        float number = round(onSurface.y / 4.0);
        float across = onSurface.y - 4.0 * number;
        float shade = fract(number * 0.618);
        color = mix(vec3(0.055, 0.125, 0.030), vec3(0.135, 0.215, 0.050), shade);
        color = mix(color, vec3(0.270, 0.150, 0.035), 0.8 * step(0.80, fract(number * 0.377)));
        color = onMoon ? mix(vec3(0.020, 0.028, 0.044), vec3(0.060, 0.074, 0.098), shade) : color;  // silver there
        color *= 0.80 + 0.4 * grit;
        color *= 1.0 + 0.6 * (1.0 - smoothstep(0.03, 0.12, abs(across)));  // a pale rib
        float veins = abs(fract(7.0 * onSurface.x - 2.2 * abs(across)) - 0.5);
        color *= 1.0 - 0.22 * smoothstep(0.38, 0.5, veins);
        open = mix(0.45, 1.0, smoothstep(0.0, 0.6, onSurface.x));  // the stems lie under other leaves
        gloss = onMoon ? 0.15 : 0.05;
    }
    else if (kind == 12.0)
    {
        outColor = vec4(toScreen(vec3(0.0015)), 1.0);
        return;
    }
    else if (kind == 15.0)
    {
        outColor = vec4(toScreen((onMoon ? vec3(0.30, 0.55, 0.85) : vec3(0.75, 0.68, 0.42)) * (ugly ? 0.4 : 1.0)), 1.0);
        return;
    }
    else if (kind == 13.0)
    {
        color = vec3(0.006, 0.008, 0.012);
        mirror = vec3(0.35, 0.30, 0.45);
        gloss = 1.0;
    }
    else if (kind == 14.0)
    {
        color = onMoon ? vec3(0.012, 0.070, 0.300) : vec3(0.42, 0.018, 0.012);
        mirror = vec3(0.06);
        gloss = 0.5;
    }
    else if (kind == 11.0)
    {
        color = (onMoon ? vec3(0.012, 0.024, 0.050) : vec3(0.040, 0.065, 0.020)) * (0.4 + 1.2 * grit);
        open = 0.6;
    }
    else
    {
        float bark = softNoise(vec3(local.x * 500.0, local.y * 500.0, local.z * 500.0) + 3.0 * softNoise(local * 160.0));
        color = mix(vec3(0.060, 0.036, 0.022), vec3(0.200, 0.130, 0.080), bark);
        color = onMoon ? mix(vec3(0.012, 0.015, 0.021), vec3(0.044, 0.051, 0.063), bark) : color;
    }

    float lit = cave ? caveBeam(placeFromCamera(worldFromCamera, inCamera)) : 0.85;
    float facingSun = dot(normal, cameraSun);
    vec3 halfway = normalize(cameraSun - direction);
    float shine = gloss * pow(max(dot(normal, halfway), 0.0), 40.0) * step(0.0, facingSun);
    vec3 light = lightSurface(color, facingSun, dot(normal, cameraUp), lit, open, shine);
    light += mirror * skyLight(reflect(direction, normal), cameraUp, cameraSun);
    if (onSurface.x < 5.0 && !dark)
    {
        // Leaves are thin, and some light comes through them.
        light += color * (jungle || lab ? vec3(0.10) : onMoon ? vec3(0.5, 0.6, 0.75) : vec3(0.9, 0.7, 0.25)) * (ugly ? 0.1 : 1.0) * max(-facingSun, 0.0);
    }
    if (dark)
    {
        // Pale like the mold.
        float gray = dot(color, vec3(0.4, 0.5, 0.1));
        light += vec3(0.90, 0.95, 0.93) * gray * (0.10 + 0.35 * pow(1.0 - abs(dot(normal, direction)), 2.0));
    }
    outColor = vec4(toScreen(light), 1.0);
}
