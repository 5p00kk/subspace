// Only the distance counts. Joined after look.glsl and mountain_air.glsl.

in vec3 local;

void main()
{
    if (local.y < cloudTop)
    {
        discard;
    }
}
