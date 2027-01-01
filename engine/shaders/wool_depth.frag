// Finds out which hair of a fluffy glove is in front, before hands.frag lights it. Joined after wool.glsl.

in vec3 atRest;
in vec3 place;

uniform float layer;  // see hands_wool.vert

void main()
{
    if (hairAt(atRest, length(place), layer).missing)
    {
        discard;
    }
}
