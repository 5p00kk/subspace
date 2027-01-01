// The same noise as softNoise(), but from pictures that are made once, which is far quicker. See
// moon_land.cpp.

uniform sampler2D moonNoise;
uniform sampler3D moonNoiseCube;

// From 0 to 1, and how steep it is along x and y.
vec3 steepNoise(vec2 position)
{
    return textureLod(moonNoise, position / 64.0, 0.0).rgb;
}

float quickNoise(vec2 position)
{
    return textureLod(moonNoise, position / 64.0, 0.0).r;
}

// And along x, y and z.
vec4 steepNoise(vec3 position)
{
    return textureLod(moonNoiseCube, position / 16.0, 0.0);
}

float quickNoise(vec3 position)
{
    return textureLod(moonNoiseCube, position / 16.0, 0.0).r;
}
