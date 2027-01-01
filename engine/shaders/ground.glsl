// The shape of the dunes. See ground.hpp. Joined after cave_shape.glsl.

uniform sampler2D groundMap;
uniform float groundReach;

const float highestGround = 0.95;  // no dune is higher, and no dip deeper

// Height, slope along x and slope along z, at a distance from the middle.
vec3 groundAt(vec2 position)
{
    if (lab || dark)
    {
        return vec3(0.0);  // a level floor
    }
    if (cave)
    {
        return caveGroundAt(position);
    }
    return textureLod(groundMap, position / (2.0 * groundReach) + 0.5, 0.0).rgb;
}
