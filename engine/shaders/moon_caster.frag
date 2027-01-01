// Only the distance counts. Joined after project.glsl and moon_sun.glsl.

in vec4 worldPosition;

void main()
{
    float toward = seenBySun(ontoSpace(worldPosition)).z;
    gl_FragDepth = clamp((sunHigh().z - toward) / (sunHigh().z - sunLow().z), 0.0, 1.0);
}
