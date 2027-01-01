// Draws the moon as the sun sees it. Joined after project.glsl, moon_place.glsl and moon_sun.glsl.

out vec4 worldPosition;

void main()
{
    worldPosition = moonPoint();
    vec4 seen = seenBySun(worldPosition);
    vec2 part = (seen.xy - sunLow().xy) / (sunHigh() - sunLow()).xy;
    gl_Position = vec4((2.0 * part - 1.0) * seen.w, 0.0, seen.w);  // with w, straight edges stay straight
}
