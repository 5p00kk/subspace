// Desert sand. Joined after look.glsl.

uniform sampler2D sandRipples;  // see sand_texture.hpp for what is in these
uniform sampler2D sandGrains;
uniform sampler2D sandShadow;   // made by shadow.frag
uniform float shadowReach;      // it covers this far from the middle
uniform bool showGrid;

struct Sand
{
    vec3 color;
    vec3 normal;  // y is up
    vec2 across;  // see sandAt()
    vec2 down;
};

// "across" and "down" are how much the position changes from one pixel to the next, so
// that the right level of detail is used.
// "slope" is that of the dune underneath, along x and z.
Sand sandAt(vec2 position, vec2 across, vec2 down, vec2 slope)
{
    Sand sand = Sand(vec3(0.0), vec3(0.0, 1.0, 0.0), across, down);
    if (jungle)
    {
        return sand;  // there is moss on all of it
    }
    vec4 waves = textureGrad(sandRipples, position / 12.0, across / 12.0, down / 12.0);
    vec4 grains = textureGrad(sandGrains, position / 1.5, across / 1.5, down / 1.5);

    // A second, turned and stretched copy varies the colour, so repeats do not show.
    vec2 turned = vec2(position.x + 0.6 * position.y, position.y - 0.6 * position.x) / 53.0;
    float patches = textureLod(sandRipples, turned, 2.0).b;

    vec2 tilt = 1.9 * (waves.rg - 0.5) * 2.0 + 0.8 * (grains.rg - 0.5) * 2.0;

    sand.normal = normalize(vec3(tilt.x - slope.x, 1.0, tilt.y - slope.y));
    sand.color = mix(vec3(0.42, 0.25, 0.125), vec3(0.66, 0.46, 0.27), smoothstep(0.2, 0.8, patches));
    sand.color *= 0.55 + 0.9 * grains.b;
    sand.color *= 0.82 + 0.30 * waves.a;  // dark, coarse grains gather in the dips
    return sand;
}

// How much of the sun can be seen from the floor, from 0 to 1.
float sunlightOnFloor(vec2 position, vec2 across, vec2 down)
{
    float size = 2.0 * shadowReach;
    return textureGrad(sandShadow, position / size + 0.5, across / size, down / size).r;
}

// Thin grooves along the tile borders, to make the shape of space easier to read.
vec3 drawGrid(vec3 color, vec2 position, vec2 pixel)
{
    if (!showGrid)
    {
        return color;
    }
    vec2 cells = lineCoverage(position, 1.0, max(1.2 * pixel, vec2(0.015)));
    vec2 tiles = lineCoverage(position - 0.5 * tileSize, tileSize, max(1.5 * pixel, vec2(0.05)));
    color *= 1.0 - 0.30 * max(cells.x, cells.y);
    return color * (1.0 - 0.65 * max(tiles.x, tiles.y));
}
