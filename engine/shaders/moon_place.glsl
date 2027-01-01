// Where the ground and the stones of the moon look are, for vertex shaders. Joined after
// project.glsl.

layout(location = 0) in vec4 inPosition;  // see moon.hpp
layout(location = 1) in vec4 inNormal;

uniform bool stands;  // one stone with a matrix of its own, or something all around the middle
uniform mat4 model;
uniform float mostAway;  // what is farther away in hyperbolic space comes only so far

vec4 moonPoint()
{
    vec3 place = inPosition.xyz;
    if (stands)
    {
        return ontoSpace(model * cornerInSpace(place));
    }
    if (hyperbolic)
    {
        // The mountains are far behind the horizon there, and numbers would not be exact so far away.
        float away = length(place.xz);
        if (away > mostAway)
        {
            place = vec3(place.x * mostAway / away, -1.0, place.z * mostAway / away);  // must not become a wall
        }
    }
    return intoSpace(place);
}

vec4 moonNormal(vec4 point)
{
    return stands ? model * facingInSpace(inPosition.xyz, inNormal.xyz) : turnIntoSpace(point, inNormal.xyz);
}
