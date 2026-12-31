// The evening sky through the hole, and black everywhere else. Joined after cave.glsl.

in vec2 screen;

uniform vec2 halfView;
uniform mat4 worldFromCamera;

out vec4 outColor;

void main()
{
    vec4 from = worldFromCamera[3];
    vec4 direction = worldFromCamera * vec4(normalize(vec3((screen * 2.0 - 1.0) * halfView, -1.0)), 0.0);

    // Nothing but what is above the hole.
    vec3 sky = caveMirror(intoFlat(from), turnIntoFlat(from, direction), 0.0) / max(caveDepth(intoFlat(from)), 0.01);
    outColor = vec4(toScreen(caveAir(sky, from, direction, 40.0)), 1.0);
}
