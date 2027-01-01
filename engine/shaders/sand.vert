// Bends the tiles of the desert floor into dunes. Joined after project.glsl and ground.glsl.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec3 inTilePosition;

uniform mat4 model;       // tile -> world
uniform mat4 modelView;   // tile -> camera, combined on the CPU in doubles
uniform mat4 projection;  // camera -> screen

out vec2 tilePosition;
out vec2 fromMiddle;      // distance from the middle of the world along x and z, in units
out vec4 worldPosition;
out vec4 cameraPosition;

void main()
{
    tilePosition = inTilePosition.xy;

    fromMiddle = intoFlat(model * inPosition).xz;

    // Go straight up from the floor. All tiles agree on which way that is.
    vec4 raised = raise(inPosition, groundAt(fromMiddle).x);
    worldPosition = model * raised;
    cameraPosition = modelView * raised;
    gl_Position = projection * cameraPosition;
    if (bentRadius > 0.0)
    {
        vec4 seen = bend(worldPosition.xyz);
        cameraPosition = bentPlace(seen, cameraPosition);
        gl_Position = projection * seen;
    }
}
