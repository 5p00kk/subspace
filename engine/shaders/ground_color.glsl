// The finished colour of the ground in every look, for all spaces. Joined after ash.glsl
// and moss.glsl.

// How much of the sky a tree leaves open at a distance from its trunk, in tree sizes.
float openBeside(float distance)
{
    return 1.0 - 0.45 * exp(-0.8 * distance * distance) - 0.25 * exp(-12.0 * distance * distance);
}

// "place" is where we are on the ground and "tile" where on the floor tiles, each with the
// size of a pixel there. "toSun" has y up.
vec3 groundColor(Sand sand, vec2 place, vec2 pixel, vec2 tile, vec2 tilePixel, vec3 toSun, float lit, float open)
{
    if (ugly)
    {
        return drawGrid(ashAt(place, pixel, groundAt(place), toSun, lit, open), tile, tilePixel);
    }
    if (jungle)
    {
        return drawGrid(mossAt(place, sand.across, sand.down, groundAt(place), toSun, lit, open), tile, tilePixel);
    }
    float facingSun = dot(sand.normal, toSun);
    if (dark)
    {
        // Fine gray dust, which the mold lights up from the side.
        vec3 dust = vec3(0.20, 0.20, 0.205) * (0.55 + 0.9 * dot(sand.color, vec3(0.33)));
        vec3 bumpy = normalize(sand.normal * vec3(0.6, 1.0, 0.6));
        return lightSurface(dust, facingSun, 1.0, lit, open, 0.0) +
               1.5 * dust * moldLight * glowAt(vec3(place.x, 0.0, place.y), bumpy);
    }
    return lightSurface(drawGrid(sand.color, tile, tilePixel), facingSun, 1.0, lit, open, 0.0);
}
