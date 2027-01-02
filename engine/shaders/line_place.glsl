// Where lines and dots of the glitch look are, for their vertex shaders. Joined after project.glsl and plant_place.glsl.

uniform bool rigid;          // it keeps its shape while space bends, unlike a plant
uniform mat4 bentModelView;  // its place -> camera in bent space
uniform vec2 halfScreen;     // half the size of the picture, in pixels

vec4 inCamera(vec4 corner)
{
    vec3 place = scale * turned(corner.xyz);
    if (bentRadius > 0.0)
    {
        return rigid ? flatten(bentModelView * vec4(place / bentRadius, 1.0)) : bend((model * vec4(place, corner.w)).xyz);
    }
    // Floor tiles are in the coordinates of their space already, and the others in units.
    return modelView * vec4(corner.w == 1.0 ? place / unitsPerRadius : place, corner.w);
}
